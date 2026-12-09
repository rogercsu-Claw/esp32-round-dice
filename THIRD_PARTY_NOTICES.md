# 第三方组件

- GC9A01 屏幕驱动来自 [Espressif ESP-BSP](https://github.com/espressif/esp-bsp/tree/850ee485e9b03c32bc2a2bbc433dbfe98c132a6d/components/lcd/esp_lcd_gc9a01)，使用 Apache-2.0。保留了[许可证](components/esp_lcd_gc9a01/license.txt)。项目调整了组件构建定义，驱动 C 源码及头文件保留上游内容。
- `main/labels.h` 和界面预览包含由 [Noto Sans SC](https://github.com/google/fonts/tree/1179807583d55291a13604e30b6affd988d08bb4/ofl/notosanssc) 渲染的位图字形。字形来源的[许可证](licenses/NotoSansSC-OFL.txt)随附。如需重新生成，下载上游可变字体，安装 Pillow，执行 `python tools/labels.py --font <字体文件>`。
