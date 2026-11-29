# 微雪 ePaper 3.97 当前实机固件

硬件：Waveshare ESP32-S3 ePaper 3.97，800×480 SSD1677 系列墨水屏、8 MB PSRAM、16 MB Flash、QMI8658、ES8311。
构建环境：`waveshare_epaper_397`。本备份日期：2026-11-29。

基于 [0x1abin/crossmux](https://github.com/0x1abin/crossmux) 的
`86ef6dccc5b243698766560c129e0106a2507d07`；SDK 基线为
`c77ef90da4ffaa5e5ce35a238e572cc023260d5e`。
本地定制代码与该上游基线一起保存在本仓库。固件内显示的上游版本仍为 `2.0.0-dev-main-86ef6dc`。

## 当前功能

- QMI8658 晃动/倾斜翻页，设置中有方向及低、中、高灵敏度选项。
- iPod 风格音乐界面，播放 SD 卡 `/music` 内的 MP3、FLAC、PCM 16 位 WAV。
- 播放/暂停、上一首/下一首、音量、列表和播放进度。
- FLAC 使用 ESP32-S3 软件解码，支持原生 FLAC 容器、8–24 位、8–96 kHz、单/双声道。
- 所有音乐目前统一转换为 **16 位、16 kHz 单声道**，由 ES8311 输出，适合板载扬声器。
- 原有阅读、字体、Wi-Fi 文件传输、USB U盘、自定义待机屏保等功能继续保留。

短按确认播放/暂停；左右选择或切歌；长按左右调音量；长按确认打开列表。
返回先打开列表，再返回退出播放器。音乐放在 SD 卡 `/music` 文件夹。

屏保是 SD 卡上的 `/sleep.bmp`，并设置 `sleepScreen=2`。固件与 SD 卡素材分开保存；
本发布不依赖某一张屏保或字体文件。当前默认电源短按忽略，按住约 0.4 秒进入待机。

## 下载与刷入

在本仓库 [Releases](https://github.com/bg4czu/crossmux-waveshare397/releases) 下载：

| 文件 | 用途 |
| --- | --- |
| `CrossMux-Waveshare397-Music-FLAC.bin` | 当前设备使用的应用镜像；原分区布局下更新写入 `0x10000` |
| `CrossMux-Waveshare397-factory.bin` | 含引导程序、分区表、初始 OTA 数据的完整安装镜像，写入 `0x0` |
| `CrossMux-Waveshare397-source-20261129.zip` | 包含已应用 IMU 配置改动的完整 SDK 工作源码快照 |
| `SHA256SUMS.txt` | 发布附件的 SHA-256 校验值 |

当前应用镜像大小 **6,396,032 字节**，SHA-256：

```text
BC1AC98002520E744BDF925C0247DCD969913D1A0B22D2B0A33E02FD7161202B
```

对于这台已经使用相同分区表的设备，只更新应用：

```sh
python -m esptool --chip esp32s3 --port COM16 --baud 921600 write-flash 0x10000 CrossMux-Waveshare397-Music-FLAC.bin
```

串口号按实际设备修改。完整安装镜像用于首次安装或恢复分区，命令为：

```sh
python -m esptool --chip esp32s3 --port COM16 --baud 921600 write-flash 0x0 CrossMux-Waveshare397-factory.bin
```

完整安装会覆盖 Flash 中的分区与片内设置；首次安装前保留原 Flash 备份。
上述命令没有写入 SD 卡。先用 `SHA256SUMS.txt` 核对下载文件。

## 编译源码

从 Git 克隆时保留上游 SDK 的固定版本，并应用仓库中的小补丁：

```sh
git clone --recurse-submodules https://github.com/bg4czu/crossmux-waveshare397.git
cd crossmux-waveshare397
git -C freeink-sdk apply ../patches/freeink-sdk-waveshare397-imu.patch
pio run -e waveshare_epaper_397
```

补丁为微雪 3.97 板卡配置加入 QMI8658。没有这一步，晃动翻页不能按当前版本工作。
Release 中的完整源码 ZIP 已包含应用补丁后的 SDK，解压编译时无需重复应用补丁。
GitHub 自动生成的普通源码 ZIP 不包含子模块，建议下载本发布附带的完整源码 ZIP。
构建工具链版本由 `platformio.ini` 固定。Windows 路径较长时，可用 `subst` 缩短工程与 PlatformIO Core 路径。

## 验证记录

- 目标固件编译成功，应用占用 `6,390,819 / 6,553,600` 字节；静态 RAM `114,260` 字节。
- COM16 刷入后 esptool 写入校验通过，正常启动。
- 用户实测 WAV、MP3、44.1 kHz / 16 位双声道 FLAC 可以播放。
- 12 组 FLAC 16/24 位、44.1/48/96 kHz、单/双声道的电脑端解码测试通过。
- 解码结果与 FFmpeg 解码加独立参考重采样逐样本一致。
- 暂停恢复、资源释放、损坏/截断文件、未知时长、超大索引和内存不足测试通过。
- 实机 FLAC 试听时解码器使用 `41,272` 字节 PSRAM，音频任务栈剩余 `2,588` 字节。
- 96 kHz 文件只完成电脑端正确性验证，尚未确认所有高采样率文件在实机上的实时播放性能。

更多实现与测试说明见 [music-player.md](docs/engineering/music-player.md)。

## 来源与许可证

保留 CrossMux、CrossPoint Reader、FreeInk SDK 原有 MIT 许可证和版权声明。
MP3 与 FLAC 解码器来自固定版本的 [mackron/dr_libs](https://github.com/mackron/dr_libs)，
源码中保留各自完整许可证与来源记录，见 `lib/hal/vendor/`。
