# 构建与维护

## 原款 Tab5

在仓库根目录运行命令。推荐 Python 3.11 和 PlatformIO Core，安装工具需 pyserial、cryptography 和 esptool 5.x。首次编译会下载固定版本的平台、编译器和库。Windows 可优先使用短路径。使用平台自带 Python 时，请把这些依赖装在同一环境。

```sh
python -m pip install platformio pyserial cryptography "esptool>=5,<6"
pio run -e tab5
python tools/package.py
```

采用 pioarduino 55.03.311、Arduino-ESP32 3.3.11、M5Unified 0.2.29、M5GFX 0.3.1。板卡引脚选用 m5stack_tab5。应用映射 [界面资源](../data/book.bin) 和 [生成索引](../src/catalog.h)。正常编译无需模型、字体或 Node.js。打包脚本检查芯片版本、应用哈希、分区及资源，再输出到被 Git 忽略的 firmware 目录。

## 首次安装

**这一步覆盖原有系统和 NVS，包括原来的设备设置及部分学习进度。** 已有设备请先备份。只想试用界面可直接运行[离线预览](../preview/Word-Isle.html)。

1. 使用 USB-C 数据线连接原款 Tab5。关闭串口监视器，按[设备说明](https://docs.m5stack.com/zh_CN/core/Tab5)进入下载模式。
2. 在 Windows 中执行 `flash.bat -CheckOnly` 只核对文件。确认是新设备或已做好备份后，使用 `flash.bat -FirstInstall -Port COM3`，将 COM3 换成实际端口，核对提示并输入 YES。脚本核对芯片修订与容量，同时初始化启动选择记录。
3. 在 FAT32 卡根目录建立 `WordIsle/books`，放入四个同名 `.wib` 文件。设备正常启动后也可以执行 `python tools/sync.py --port COM3 --books 3a 3b 4a 4b`。同步会替换同名词包，传输中请勿拔卡或断电。
4. 用 `python tools/sync.py --port COM3 --status` 查询状态。正常示例词数为 12、12、12、12。使用 `--check 3a 3b 4a 4b` 可切换教材、检查图音和答题流程，会播放示例音频。

没有有效课程时设备会提示插卡或同步。各学员记录按词包布局区分，位于 `/WordIsle/state/`。轮换存档不能防止整张 SD 卡损坏。更换词序、重装或换卡前请将整个 WordIsle 文件夹另行备份。

## 实机检查与截图

在装有配套示例词包的 Tab5 上回到首页。先关闭串口监视器，再选择要测的功能。以下命令使用临时学员，检查结束后核对原有档案和设置。测试期间请勿点按屏幕。

```sh
python tools/verify_games.py --port COM3 --ui-only --frames .work/ui-frames
python tools/verify_games.py --port COM3 --parent-only --frames .work/parent-frames
python tools/verify_games.py --port COM3 --frames .work/game-frames
```

第一条使用临时学员检查屏幕方向、锁屏背光、读卡和学习页，以及单元与整册清除和撤销，输出 19 张图。方向页只在测试会话内切换，不会写入机身偏好。第二条检查家长中心、扫码页、学习到时和校时提醒，输出 4 张图。测试只用演示凭据，不开启真实热点。第三条运行五款游戏各两局，输出 18 张图。输出目录必须是新目录。省略 `--frames` 及其路径可只运行检查。

测试工具核对图像长度、CRC32 和显示采样。实机端需另行确认实体手机连接、音质和手动操作体验。参见[家长中心指南](family.md)及[验证记录](verification.md)。

### 方向记忆复测

选择「学习设置 → 屏幕方向 → 旋转 180°」，等设备显示「已保存」再复位。确认首页、锁屏和触摸跟随方向，最后选回「默认方向」再复位。方向保存在 NVS 的独立键 `flip180` 中，无需改动 SD 卡。首次安装或清除 NVS 会恢复默认方向。

调试时可在首页通过 USB 串口发送 `WI2 ORIENT` 查看当前方向、已保存方向和按钮坐标检查结果。追加参数 `0` 或 `1` 会调用设置按钮，分别保存默认方向或旋转 180°，不会自动重启。串口命令以换行结束。

## 维护词库

1. 参照[编辑说明](sample-books.md)解包、修改并验证新文件，确认新包放在 books 目录、同名清单匹配。
2. 运行 `python tools/book_index.py --write` 更新家长页面使用的四个词包摘要。只检查时省略 `--write`。此操作不需要制图、重建字体或更换签名密钥。
3. 重新编译应用和[离线预览](../tools/preview/README.md)。手机传输只接受当前固件登记的四个包。设备从 SD 读取或经 USB 同步会检查格式、长度与 CRC。
4. 文件名 3a、3b、4a、4b 为固定存储槽位。更改显示标题时请同时更新 `src/library.h` 与 `src/family_web.h`。每册最多 220 项、12 MiB，第一个槽位最多 8 个单元，其他各 6 个。

## 更新界面和插图

仅在修改插图、字体或界面中文文案时需要重新生成资源。使用 Node.js 20+ 和 sharp，以及带 Pillow、fontTools 的 Python 环境。按原始图集的网格更新 [data/ui](../data/ui) 并保留 PNG 透明通道。准备 Noto Sans 和 Gelasio 可变字体，分别命名为 `sans.ttf` 与 `serif.ttf`，放入 `.work/fonts/`，也可用 ISLE_FONT_DIR 指定目录。用 ISLE_SC_FONT 指定 Noto Sans SC 可变字体文件。

```sh
npm install --no-save --no-package-lock sharp
python -m pip install Pillow fonttools
node tools/ui_assets.cjs
python tools/pack.py
python tools/book_index.py
```

`ui_assets.cjs` 检查每个新增图标的透明边界和有效面积，按使用尺寸预先缩放，写入 RGB565 和 8 位透明度。中间文件 tiles.bin 和 tiles.json 无需提交。跟踪变更时将 data/book.bin、data/manifest.json、src/catalog.h 连同源图一起更新。

## 签名与更新

固件使用两个 0x7E0000 字节的应用分区，选择记录在 0xFD0000。正常更新先校验 ECDSA P-256 签名及递增版本号，再写备用分区。应用没有配置启动失败自动回滚。请勿跨课程版本混刷，签名和版本检查不能判断不同版本的词库是否匹配。签名机制仅覆盖升级路径，不提供存储加密。

仓库提供公钥，不含私钥。若要为自己的设备签发更新，**首次编译前**请将现有 src/ota_key.h 另存到工程之外，再运行 `python tools/sign_update.py --init`，创建自己的密钥对并重新编译首次安装镜像。保管好 `.work/ota-signing.pem` 的独立备份。已经安装的固件只接受其内置公钥对应的签名。

后续先递增 `src/ota3.h` 的 ReleaseID，重新编译和打包，再运行 `python tools/sign_update.py`。连接已启动的设备，退出跟读和家长中心，执行 `flash.bat -Update -CheckOnly` 离线验签，再用 `flash.bat -Update -Port COM3` 安装。USB 方式会自动重启并读取运行分区验签。手机方式在家长页面选择 `.wiu`，安装成功后按提示重启。
