# 词屿 Tabword

一台运行在 **M5Stack Tab5 原款** 上的离线英语单词机。孩子可以看图认词、听例句、在屏幕上拼写，也可以让设备报听写，自己拿纸笔作答。

[下载单文件预览](https://github.com/doublemarkpro/tabword/raw/refs/heads/main/preview/Word-Isle.html) · [构建和安装](docs/build.md) · [编辑词包](docs/sample-books.md) · [全部截图](docs/screens)

![词屿首页，动物朋友第一单元](docs/screens/home.png)

## 先试一遍

下载 [Word-Isle.html](preview/Word-Isle.html)，用 Chrome 或 Edge 打开。点击「开始学习」或按 Enter，选图后点「听例句」或「听音拼写」。按 C 打开学习中心，按 B 换书。网页内嵌全部示例资源，打开后可以断网使用。进度保存在当前浏览器，与设备各自独立。

本仓库提供 4 册原创主题编排的示例，合计 **8 个单元、48 张图卡、96 段语音**。每张卡都包含英文、音标、中文释义、双语例句和两段发音。四册分别是动物朋友、美味餐桌、城市出行、校园生活。示例使用原创封面，不包含出版社教材原表或封面。

| 主题词库 | 学习中心 |
| --- | --- |
| ![四册](docs/screens/books.png) | ![学习中心](docs/screens/center.png) |

## 学习与复习

- **认词与跟读**　点读、连读、慢速播放、看词选图、选中文释义。实机可录下单词或例句，回听并对比节奏。退出跟读后清除录音，设备不判断音素对错。
- **听写与考试**　首页的听写练习跟随当前单元。自选听写可以跨单元，按词表、生词或错词筛选，支持纸笔倒计时、逐题反馈和交卷后重做。
- **学习档案**　可为三位学员分别设置目标、管理生词、查看报告。每册有两份轮换存档和一份手动备份。
- **家长连接**　从设备开启临时热点，手机浏览器配对后可查看学习报告、校准时间、传入配套词包或升级固件。无需云端账号。
- **显示与声音**　浅色和深色两套主题，支持亮度调整、内置扬声器及 3.5 mm 有线耳机。

| 单词详情 | 自选听写 |
| --- | --- |
| ![例句、释义与拼写](docs/screens/card.png) | ![听写设置](docs/screens/drill.png) |
| 跟读练习 | 学习报告 |
| ![跟读示范](docs/screens/voice.png) | ![学习趋势](docs/screens/report.png) |

## 海岛游戏

![五种玩法和我的海岛](docs/screens/games.png)

用当前单元的单词翻牌配对、拼字造船、听音捕鱼、图文消消乐或灯塔闯关。独立答对可得星星。进入「我的小岛」查看打卡与徽章。

| 字母拼船 | 听音捕鱼 |
| --- | --- |
| ![字母拼船](docs/screens/boat.png) | ![听音捕鱼](docs/screens/fish.png) |
| 灯塔闯关 | 我的海岛 · 深色模式 |
| ![灯塔闯关](docs/screens/beacon.png) | ![我的海岛](docs/screens/island-dark.png) |

## 在 Tab5 上使用

需要原款 Tab5、FAT32 microSD 卡和 USB-C 数据线。目标板使用 ESP32-P4 ES、16 MiB Flash 和 32 MiB PSRAM。**Tab5X 和 ESP32-P4 Rev 3.x 不适用。** 仓库已包含构建资源，正常编译无需生成插图、音频或字库。

```sh
pio run -e tab5
python tools/package.py
```

先阅读[安装与升级说明](docs/build.md)。首次安装会覆盖旧系统及 NVS。关机后把 [books](books) 中的四个 `.wib` 文件放进 SD 卡的 `/WordIsle/books/`，也可以在设备正常启动后通过 USB 同步。已有其他课程的用户请先备份整张卡，示例包使用相同的四个文件名。

## 项目结构

| 路径 | 用途 |
| --- | --- |
| [src](src) | 固件、触摸界面、课程解析、学习与游戏、音频、热点、存档和签名升级 |
| [books](books) | 四个 WSI2 示例词包、清单和素材署名 |
| [data](data) | 可直接编译的界面资源、图集源文件与摘要 |
| [tools](tools) | 编译、USB 同步、制包、签名与测试工具 |
| [tools/preview](tools/preview) | 将固件学习逻辑与渲染器编译为 WebAssembly 的工具 |
| [tests](tests) | 游戏、耳机切换和家长页面的离线测试 |

[验证记录与边界](docs/verification.md) · [预览快捷键与开发说明](tools/preview/README.md) · [图像、音频及字体署名](docs/sample-books.md)

界面使用 ImageGen 生成的图标和示例封面。示例中部分资源来自 [Word Atlas](https://github.com/designfuchen/word-atlas)，按 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 使用并调整尺寸、格式和音量。各文件的素材许可与署名请随文件保留。
