# 示例词包与离线编辑

四册按主题独立选词，每册 2 个单元，每单元 6 个词。每项都有插图、词性、美式音标、中文释义、英文例句、译文及两段发音，共 48 张图和 96 段音频。全部词卡可用作看图题。`3a` 到 `4b` 是设备上的文件槽位，示例不对应教材年级或学期。

| 槽位与文件 | 主题 | Unit 1 | Unit 2 |
| --- | --- | --- | --- |
| [3a.wib](../books/3a.wib) · [清单](../books/3a.json) | 动物朋友 | 身边动物 | 野生动物 |
| [3b.wib](../books/3b.wib) · [清单](../books/3b.json) | 美味餐桌 | 果蔬篮 | 餐桌美食 |
| [4a.wib](../books/4a.wib) · [清单](../books/4a.json) | 城市出行 | 交通工具 | 城市地标 |
| [4b.wib](../books/4b.wib) · [清单](../books/4b.json) | 校园生活 | 学习用品 | 课后运动 |

## 验证和重建

在项目根目录使用 Python 3.10 或更高版本。以下操作只读写本地文件，无需网络、设备、语音模型或第三方 Python 包。第一条命令检查原包，第二条解包到 `samples/`，第三条在独立目录重新制包，第四条检查重建结果。

```sh
python tools/sample_books.py check
python tools/sample_books.py unpack
python tools/sample_books.py pack --books samples/rebuilt
python tools/sample_books.py check --books samples/rebuilt
```

未改动内容时，重建的四个二进制包与 JSON 清单应分别和原文件逐字节一致。检查包含包头、CRC32、各字段与媒体偏移、图像尺寸、逐段 IMA 解码、音量、字形表、SHA-256 及重新编码比对。检查不判断图片和音频的语义，修改后请再点读试听。

每条命令都可追加 `--slot 3a` 只处理一册。用 `--source` 指定可编辑目录，用 `--books` 指定二进制目录。已有输出时默认停止，允许覆盖需要显式追加 `--replace`，请先备份修改过的文件。

## 编辑一张卡

解包后打开 `samples/3a/course.json`，第一条是 dog。可先把中文释义从「狗」改为「狗狗」，再重新制包。这次修改仅复用现有字形。每册可编辑文件的用途如下。

| 文件 | 作用 |
| --- | --- |
| `book.json` | 本册标题、单元名、署名和素材编号。单元名随词包显示，书架的册名由固件显示。 |
| `course.json` | 词卡数组，字段 `word`、`zh`、`pos`、`ipa`、`example`、`example_zh` 分别对应英文词、释义、词性、音标、例句和译文。 |
| `000.jpg` | 第一张卡的 288 × 288、8 位、三通道基线 JPEG。后续文件依次编号。 |
| `000w.ima`、`000s.ima` | 第一张卡的单词和例句音频。16 kHz 单声道无头 IMA ADPCM，每段独立初始化，预测值和步长索引从零开始，每字节先读高 4 位。 |
| `glyphs.bin` | 当前书包的两套非 ASCII 字形缓存。已有字形可以直接复用。 |

- 每册按 `unit` 从 0 连续分组，与 `book.json` 中单元名的顺序相同。为使用完整游戏，建议每单元至少 6 个不同的常用词。拼船游戏使用 2 到 10 个英文字母的词。
- `group` 为同类词的数字编号，`related` 为易混淆词的数字编号。相同的非零 `related` 会阻止这些词同时出现在同一道选择题中。比如葡萄插图的果盘里还有苹果。`visual` 为真时，该词可用于看图题。每册至少需要 4 张此类图，或全部设为假。每个词都仍需提供一张插图。
- 此工具面向示例中的常用词，词头和英文例句均用 ASCII，分别最多 30 和 62 个字符，例句须包含词头。改变词头或英文句子时要同步替换对应音频。调整卡片顺序时同时重排图片、两段音频和素材编号。
- 保存新词包时请同步更新 `book.json` 的 `credits`，确认自己有权分发所用资料。更换教材或词序前先备份设备上的学习记录。将新包用于已登记教材哈希的家长页时，还需同步更新固件中的教材索引。

如要添加新的中文或音标字符，请在本机安装 Pillow，并准备 Noto Sans 和 Noto Sans SC 可变字体文件。将以下示例路径换成实际路径。为保持原文件不变，这里单独输出到 `samples/new-fonts/`。

```sh
python tools/sample_books.py pack --slot 3a --books samples/new-fonts --fonts /path/NotoSans.ttf /path/NotoSansSC.ttf
python tools/sample_books.py check --slot 3a --books samples/new-fonts
```

## 素材来源

- 插图、美式单词音频与音标参考来自 [Word Atlas contributors](https://github.com/designfuchen/word-atlas/tree/707b475535483e45dacb65643fb7a13e445ac693/public/atlas)，依照该项目[内容许可](https://github.com/designfuchen/word-atlas/blob/707b475535483e45dacb65643fb7a13e445ac693/CONTENT_LICENSE.md)的 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 使用。四份清单中的 `credits.ids` 与卡片依次对应。将编号代入上游的 `img/{id}.webp` 和 `audio/us/{id}.mp3` 可定位原图与单词音频，例如 [dog 原图](https://github.com/designfuchen/word-atlas/blob/707b475535483e45dacb65643fb7a13e445ac693/public/atlas/img/dog.webp)和 [dog 发音](https://github.com/designfuchen/word-atlas/blob/707b475535483e45dacb65643fb7a13e445ac693/public/atlas/audio/us/dog.mp3)。插图经过缩放及 JPEG 转换，音频经过静音裁切、响度调整、重采样和 ADPCM 转码，音标按美音核对并调整。再分发时请保留署名、许可链接、素材清单和变更说明。
- 例句、译文和练习分组由项目编写。示例句音频使用 [Kokoro-82M](https://huggingface.co/hexgrad/Kokoro-82M) 的 `af_heart` 合成，包内只存成品音频。图片用于指示词义，例句可描述其他场景。
- 字形取自 [Noto Sans](NotoSans-OFL.txt) 和 [Noto Sans SC](NotoSansSC-OFL.txt)，按 SIL Open Font License 1.1 使用。请随包保留相应许可文件。
