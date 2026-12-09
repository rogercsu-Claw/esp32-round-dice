#include "game.h"
#include <stdlib.h>

#include "bootloader_random.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_lcd_gc9a01.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

enum { LCD_BL = 3, LCD_DC = 2, LCD_CLK = 6, LCD_MOSI = 7, LCD_CS = 10,
       TP_SDA = 4, TP_SCL = 5, TP_RST = 1, TP_INT = 0 };
enum { TOUCH_TIMEOUT_MS = 30 };
_Static_assert(pdMS_TO_TICKS(TOUCH_TIMEOUT_MS) >= 2,
               "I2C touch operations must be able to wait for completion");
static const char *TAG = "round_dice";

static SemaphoreHandle_t lcd_done;
static esp_lcd_panel_handle_t panel;
static i2c_master_dev_handle_t touch_chip;

static void pause_ms(unsigned ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static bool display_done(esp_lcd_panel_io_handle_t io,
                         esp_lcd_panel_io_event_data_t *data, void *ctx)
{
    (void)io;
    (void)data;
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(ctx, &wake);
    return wake == pdTRUE;
}

static void init_display(void)
{
    ESP_ERROR_CHECK(gpio_set_direction(LCD_BL, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(LCD_BL, 0));
    spi_bus_config_t bus = {
        .mosi_io_num = LCD_MOSI, .miso_io_num = -1, .sclk_io_num = LCD_CLK,
        .quadwp_io_num = -1, .quadhd_io_num = -1,
        .max_transfer_sz = SCREEN * SCREEN * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    lcd_done = xSemaphoreCreateBinary();
    configASSERT(lcd_done);
    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_spi_config_t io_cfg = {
        .cs_gpio_num = LCD_CS, .dc_gpio_num = LCD_DC, .spi_mode = 0,
        .pclk_hz = 40 * 1000 * 1000, .trans_queue_depth = 1,
        .lcd_cmd_bits = 8, .lcd_param_bits = 8,
        .on_color_trans_done = display_done, .user_ctx = lcd_done,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &io_cfg, &io));
    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = -1, .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_gc9a01(io, &panel_cfg, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, true));
    // Correct left-right mirroring on the installed panel.
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, true, false));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
}

static void init_touch(void)
{
    ESP_ERROR_CHECK(gpio_set_direction(TP_INT, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(TP_INT, 1));
    pause_ms(10);
    ESP_ERROR_CHECK(gpio_set_level(TP_INT, 0));
    pause_ms(10);
    ESP_ERROR_CHECK(gpio_set_direction(TP_INT, GPIO_MODE_INPUT));
    ESP_ERROR_CHECK(gpio_set_direction(TP_RST, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(TP_RST, 0));
    pause_ms(20);
    ESP_ERROR_CHECK(gpio_set_level(TP_RST, 1));
    pause_ms(300);

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0, .sda_io_num = TP_SDA, .scl_io_num = TP_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x15,
        .scl_speed_hz = 100000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &cfg, &touch_chip));

    const uint8_t wake[] = {0xfe, 0xff};
    esp_err_t err = i2c_master_transmit(touch_chip, wake, sizeof(wake), TOUCH_TIMEOUT_MS);
    ESP_LOGI(TAG, "CST816D initialization: %s", esp_err_to_name(err));
}

static esp_err_t read_touch(uint8_t data[5])
{
    // 0x02 is finger count. 0x03..0x06 hold 12-bit X and Y.
    const uint8_t start = 0x02;
    return i2c_master_transmit_receive(touch_chip, &start, 1, data, 5, TOUCH_TIMEOUT_MS);
}

static void redraw(uint16_t *pixels, const Game *game, uint32_t now)
{
    draw_screen(pixels, game, now);
    // The display consumes RGB565 with the most significant byte first.
    for (unsigned i = 0; i < SCREEN * SCREEN; ++i)
        pixels[i] = __builtin_bswap16(pixels[i]);
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, 0, SCREEN, SCREEN, pixels));
    if (xSemaphoreTake(lcd_done, pdMS_TO_TICKS(250)) != pdTRUE) {
        ESP_LOGE(TAG, "LCD transfer timed out");
        abort();
    }
}

void app_main(void)
{
    uint16_t *pixels = heap_caps_malloc(SCREEN * SCREEN * sizeof(*pixels),
                                       MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!pixels) {
        ESP_LOGE(TAG, "Could not allocate the LCD frame buffer");
        return;
    }
    init_display();
    init_touch();
    // This build leaves Wi-Fi, Bluetooth, and the ADC unused.
    bootloader_random_enable();

    Game game;
    game_init(&game);
    redraw(pixels, &game, 0);
    ESP_ERROR_CHECK(gpio_set_level(LCD_BL, 1));
    ESP_LOGI(TAG, "DICE_READY %dx%d", SCREEN, SCREEN);
    unsigned drawn_players = game.players;
    unsigned drawn_player = game.player;
    Phase drawn_phase = game.phase;
    uint32_t last_frame = 0;
    int x = 0, y = 0;
    bool last_down = false;
    bool first_touch_sample = true;
    bool touch_read_error = false;

    for (;;) {
        uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
        uint8_t data[5];
        esp_err_t touch_status = read_touch(data);
        if (touch_status == ESP_OK) {
            if (first_touch_sample || touch_read_error) {
                ESP_LOGI(TAG, "Touch register read OK");
                first_touch_sample = false;
                touch_read_error = false;
            }
            bool down = (data[0] & 0x0f) != 0;
            if (down) {
                int raw_x = ((data[1] & 0x0f) << 8) | data[2];
                // Apply the same horizontal flip as the panel.
                x = SCREEN - 1 - raw_x;
                y = ((data[3] & 0x0f) << 8) | data[4];
            }
            if (down != last_down) {
                game_input(&game, down, x, y, now, esp_random);
                last_down = down;
                ESP_LOGI(TAG, "Touch %s at %d,%d (phase %d)",
                         down ? "down" : "up", x, y, game.phase);
            }
        } else if (!touch_read_error) {
            ESP_LOGW(TAG, "Touch register read failed: %s", esp_err_to_name(touch_status));
            touch_read_error = true;
        }

        game_tick(&game, now);
        bool changed = game.phase != drawn_phase || game.players != drawn_players
                       || game.player != drawn_player;
        bool moving = game.phase == CHARGING || game.phase == ROLLING;
        if (changed || (moving && now - last_frame >= 40)) {
            if (game.phase == RESULT && changed)
                ESP_LOGI(TAG, "Player %u rolled %u", game.player + 1, game.face);
            redraw(pixels, &game, now);
            drawn_phase = game.phase;
            drawn_players = game.players;
            drawn_player = game.player;
            last_frame = now;
        }
        pause_ms(10);
    }
}
