# testyolo

这是一个用 C++ 写的测试 yolo 视觉模型推理的测试程序。
程序调用 ffmpeg 解码用户选择的视频文件，对视频帧进行推理，然后将视频帧和目标框显示在窗口上。

为了观察 NMS 的效果，NMS 之前的所有候选框用灰色绘制在视频上，NMS 之后剩下的框用红色绘制，框上的文字分别是：类别 id、类别名称、置信度、objectness、类别得分。

![用户界面](./doc/screenshot.png "用户界面演示")

## 技术栈

- **Qt6**: 用户界面（Core, Gui, Widgets, Network）
- **FFmpeg**: 视频解码（libavcodec, libavformat, libavutil, libswscale, libswresample）
- **NCNN**: 目标检测推理引擎（CPU 推理）

## 构建依赖

### Ubuntu/Debian

```bash
# 安装 Qt6
sudo apt-get install qt6-base-dev libqt6network6

# 安装 FFmpeg
sudo apt-get install libavcodec-dev libavformat-dev libavutil-dev libswscale-dev libswresample-dev

# 安装 pkg-config
sudo apt-get install pkg-config

# 安装 NCNN（可选，用于目标检测）
sudo apt-get install libncnn-dev
```

## 构建

```bash
mkdir build && cd build
cmake ..
make
```

## 模型准备

### NCNN 模型转换

程序使用 NCNN 作为推理引擎，需要将 YOLOX ONNX 模型转换为 NCNN 格式：

```bash
# 安装 NCNN 工具
sudo apt-get install ncnn-tools

# 转换模型
cd build
onnx2ncnn yolox_s.onnx yolox_s.ncnn.param yolox_s.ncnn.bin
```

详细转换指南见 [doc/ncnn_model_convert.md](doc/ncnn_model_convert.md)

### 模型文件位置

将转换后的模型文件放在程序运行目录：

- `yolox_s.ncnn.param`
- `yolox_s.ncnn.bin`

或者使用不带扩展名的名称：

- `yolox_s.param`
- `yolox_s.bin`

## 运行

```bash
cd build
./testyolo
```

1. 点击"打开文件或 URL"按钮
2. 选择视频文件（支持 mp4, avi, mkv, mov, wmv, flv, webm）
3. 点击"播放"按钮开始播放和检测
4. 使用滑杆调整检测阈值

## 特性

- 支持本地视频文件播放
- 实时 YOLOX 目标检测
- 可调节置信度阈值
- 显示 NMS 前后的检测框对比
- 支持 CPU 多核推理

## 未来计划

- Vulkan GPU 加速支持
- 更多 YOLO 模型支持
