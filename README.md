# 词屿 Tabword 3.2.2

一台运行在 **M5Stack Tab5 原款** 上的离线英语单词机。孩子可以看图认词、听例句、在屏幕上拼写，也可以让设备报听写，自己拿纸笔作答。家长用手机扫码就能看错词、打印周报和调整学习时间。

[下载单词机预览](https://github.com/doublemarkpro/tabword/raw/refs/heads/main/preview/Word-Isle.html) · [下载家长中心演示](https://github.com/doublemarkpro/tabword/raw/refs/heads/main/preview/Family-Center.html) · [构建和安装](docs/build.md) · [编辑词包](docs/sample-books.md) · [实机截图](docs/device)

![词屿首页，动物朋友第一单元](docs/screens/home.png)

## 3.2.2 屏幕方向

支架挡住接口时，可以把 Tab5 倒过来放。点 **首页齿轮 → 屏幕方向 → 旋转 180°**。看到「已保存」后重启或按复位键，画面和触摸方向会一起翻转。要切回来，选「默认方向」后再次重启。

方向保存在机身里，所有学员和词包共用。选择时画面保持原方向，页顶显示当前方向，底部显示下次启动的方向。离线网页中刷新页面即可模拟重启。

| 学习设置 · 右上角进入 | 屏幕方向 · 点选后保存 |
| --- | --- |
| ![原款 Tab5 设置界面](docs/device/settings.png) | ![已选旋转 180 度，重启生效](docs/device/orientation.png) |

## 3.2.1 的变化

在首页点右上角齿轮，进入 **学习设置**。下图来自原款 Tab5 的屏幕回读。锁屏画面是在唤醒时看到的内容，设备熄屏期间背光为零。

| 唤醒锁屏 | 深色模式 |
| --- | --- |
| ![唤醒后长按解锁](docs/device/lock.png) | ![深色设置页](docs/device/night.png) |
| 长按解锁 · 起步 | 长按解锁 · 按住途中 |
| ![解锁条圆头](docs/device/lock-start.png) | ![长按中](docs/device/lock-part.png) |

- **防误触**　从首页或设置点「锁屏」会立即熄屏。轻触一次唤醒，松手后按住「长按解锁」1.5 秒。唤醒后闲置 10 秒会再熄屏。此功能不设密码。
- **进度管理**　从设置或学员档案进入「管理进度」，核对学员和书名，选单元或整册，再确认清除。会重置认读、听写、错题和复习，保留生词本、星星、学习历史和考试成绩。在结果页可以立即撤销，点「完成」或离开后撤销入口关闭。
- **读卡与切换**　[检查存储卡](docs/device/check.png)和加载词包时显示进度。书架显示当前学员每册的已学比例，读不到记录时显示未知状态。
- **显示与声音**　支持双缓冲整帧切换，减少换词和拼写时的闪屏。播放异常时会尝试恢复，也可以在设置点「恢复声音」重启音频并试听。

下面两张图用公开示例演示，清除前请确认范围。更多画面见[实机截图](docs/device)与[示例预览](docs/screens)。

| 选择范围 | 清除后撤销 |
| --- | --- |
| ![选择学员当前词库的单元或整册](docs/screens/progress.png) | ![撤销与完成按钮](docs/screens/cleared.png) |

## 家长中心

打开 **学习中心 → 家长中心 → 开启家长热点**。用手机先扫左码连 Wi-Fi，提示无互联网时选择保持连接。再扫右码打开网页，输入 Tab5 上显示的 8 位配对码。无需安装 App 或注册账号。

| 连接手机 · 浅色 | 连接手机 · 深色 |
| --- | --- |
| ![浅色连接页](docs/device/qr-day.png) | ![深色连接页](docs/device/qr-night.png) |
| 当天学习时间用完 | 设备日期需要校准 |
| ![学习到时](docs/device/rest.png) | ![日期校准提示](docs/device/clock-rest.png) |

这四张图由原款 Tab5 在 3.1.0 测试模式下回读。图中的网络、地址、配对码和学习用量都是演示值，请扫自己设备上的码。

| 今天 | 周报 | 计划 |
| --- | --- | --- |
| ![学员目标和错误拼写](docs/phone/today.png) | ![最近七天报告](docs/phone/week.png) | ![分册目标和学员限时](docs/phone/plan.png) |

上方手机页面使用「校园生活」的模拟记录。下载 [Family-Center.html](preview/Family-Center.html) 后在浏览器打开，可试着查看 [错词详情](docs/phone/mistakes.png)、打印周报或保存计划。演示不连接设备，刷新后还原。

- **目标按册保存**　新学、听写、复习和纠错可分别调整。每册示例有 12 个词，新学可选 5、10 或 12。
- **时间按学员累计**　当天换书继续计时。默认不限时，可设为 5～120 分钟。到点后可从休息页进入家长中心。
- **连接留在本地**　热点只允许一部手机接入，最长开放十分钟。用完可立即断开。[连接、校时与限时说明](docs/family.md)

## 试用示例词库

下载 [Word-Isle.html](preview/Word-Isle.html)，用 Chrome 或 Edge 打开。点击「开始学习」或按 Enter，选图后点「听例句」或「听音拼写」。按 C 打开学习中心，按 B 换书。网页内嵌全部示例资源，打开后可以断网使用。进度保存在当前浏览器，与设备各自独立。

本仓库仅提供 4 册原创主题编排的示例，合计 **8 个单元、48 张图卡、96 段语音**。每张卡都包含英文、音标、中文释义、双语例句和两段发音。四册分别是动物朋友、美味餐桌、城市出行、校园生活。示例使用原创封面。仓库不附带出版社教材、配套课文、原版封面和音视频资源。下方界面均由[公开示例的离线预览](docs/screens)生成。

| 主题词库 | 学习中心 |
| --- | --- |
| ![四册](docs/screens/books.png) | ![学习中心](docs/screens/center.png) |

## 学习与复习

- **认词与跟读**　点读、连读、慢速播放、看词选图、选中文释义。实机可录下单词或例句，回听并对比节奏。退出跟读后清除录音，设备不判断音素对错。
- **听写与考试**　首页的听写练习跟随当前单元。自选听写可以跨单元，按词表、生词或错词筛选，支持纸笔倒计时、逐题反馈和交卷后重做。
- **学习档案**　可为三位学员分别设置目标、管理生词、查看报告。每册有两份轮换存档和一份手动备份。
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

先阅读[安装与升级说明](docs/build.md)。首次安装会覆盖旧系统及 NVS。关机后把 [books](books) 中的四个 `.wib` 文件放进 SD 卡的 `/WordIsle/books/`，也可以在设备正常启动后通过 USB 同步。**示例包占用四个固定文件名。** 已有课程请先备份整张卡，建议使用单独的测试卡。公开示例与其他课程版本的固件和词包请勿混用。

## 项目结构

| 路径 | 用途 |
| --- | --- |
| [src](src) | 固件、触摸界面、课程解析、学习与游戏、音频、热点、存档和签名升级 |
| [books](books) | 四个 WSI2 示例词包、清单和素材署名 |
| [data](data) | 可直接编译的界面资源、图集源文件与摘要 |
| [tools](tools) | 编译、USB 同步、制包、签名与测试工具 |
| [tools/preview](tools/preview) | 将固件学习逻辑与渲染器编译为 WebAssembly 的工具 |
| [tests](tests) | 进度与存储、锁屏、游戏、音频、学员限时和家长接口测试 |

[验证记录与边界](docs/verification.md) · [预览快捷键与开发说明](tools/preview/README.md) · [图像、音频及字体署名](docs/sample-books.md)

界面使用 ImageGen 生成的图标和示例封面。示例中部分资源来自 [Word Atlas](https://github.com/designfuchen/word-atlas)，按 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 使用并调整尺寸、格式和音量。各文件的素材许可与署名请随文件保留。
