idf_component_register(SRCS "board.c" "game.c" "draw.c"
    INCLUDE_DIRS "." PRIV_REQUIRES esp_driver_gpio esp_driver_spi esp_driver_i2c
    esp_lcd_gc9a01 esp_timer esp_hw_support bootloader_support esp_driver_usb_serial_jtag)
