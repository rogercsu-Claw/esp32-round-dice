# 掷个骰 · ESP32 圆屏骰子

一款运行在 **ESP32-2424S012C-I 电容触摸版**上的离线骰子游戏。适合 2–8 人轮流玩，默认 4 人。

![选人数、充能、转动、换人和结算](round-dice-preview.png)

1. 选人数，点「开始一轮」。
2. 按住屏幕中央的骰子充能，松手后骰子转动，再停在 1–6 点。充能最多 1.5 秒，只影响动画。
3. 点「换下一位」。最后一人掷完后，屏幕会列出所有玩家的点数。可以直接再开一轮。

## 编译与烧录

使用 ESP-IDF 6.1.1，目标为 ESP32-C3。中文字形已生成到 `main/labels.h`，编译无需安装字体。用数据线连接开发板后，在 ESP-IDF 终端执行以下命令，把 `COM7` 换成实际串口。

```powershell
idf.py set-target esp32c3
idf.py build
idf.py -p COM7 flash
```

`flash` 会写入引导程序、分区表和应用。需要保留现有固件时，先备份原板的 Flash。串口消失和屏幕全黑同时发生时，先重新插紧 Type-C，并确认电脑重新识别了串口。如果无法自动进入下载模式，按住 BOOT，点按 RESET 后松开 BOOT。

## 开发

- `main/game.c` 管理玩家、充能和结算。
- `main/draw.c` 绘制圆屏和骰子动画。
- `main/board.c` 连接 GC9A01 屏幕及 CST816D 触摸控制器。
- `tools/smoke.c` 在电脑上跑完整回合，并导出用于预览的屏幕帧。

此仓库版本通过 ESP32-C3 编译和桌面整轮测试。原板上已验证刷写、触摸与掷骰，仓库所用的 Noto Sans SC 字形通过桌面渲染验证。

界面参考 [圆屏表盘](https://github.com/fbiego/esp32-c3-mini)、[同板骰子示例](https://github.com/andredurao/esp32-2424S012/tree/a8a37cf199a8f16f1bd8c8b608d580f5632bc869/platformio/03_dice) 和 [Dice Box](https://github.com/3d-dice/dice-box)。屏幕驱动的来源及字形许可以[第三方说明](THIRD_PARTY_NOTICES.md)为准。
