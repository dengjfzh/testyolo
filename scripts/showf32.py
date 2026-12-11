#!/usr/bin/env python3

import sys
import numpy as np
import matplotlib.pyplot as plt

# 检查参数数量 (脚本名 + 分辨率 + 文件路径 = 3个参数)
if len(sys.argv) != 3:
    print("用法: python3 test.py <width>x<height> <path_to_file>")
    print("示例: python3 test.py 640x272 data.f32")
    sys.exit(1)

# 1. 解析分辨率和文件路径
resolution_str = sys.argv[1]
file_path = sys.argv[2]

try:
    width_str, height_str = resolution_str.lower().split('x')
    width = int(width_str)
    height = int(height_str)
except ValueError:
    print(f"错误: 分辨率格式 '{resolution_str}' 不正确。请使用 <width>x<height>")
    sys.exit(1)

channels = 3  # B, G, R 三个通道

# 2. 读取数据
try:
    data = np.fromfile(file_path, dtype=np.float32)
except FileNotFoundError:
    print(f"错误: 找不到文件 {file_path}")
    sys.exit(1)

# 简单的数据大小校验
expected_size = width * height * channels
if data.size < expected_size:
    print(f"警告: 文件数据量 ({data.size}) 小于期望的 {width}x{height}x{channels} ({expected_size})")
    sys.exit(1)

# 仅取第一帧的数据
data = data[:expected_size]

# 3. 核心转换：BGR Planar (CHW) -> RGB Interleaved (HWC)
try:
    # 先将一维数组 reshape 为 (3, H, W)，此时通道顺序是 B, G, R
    image_planar = data.reshape((channels, height, width))
    
    # 反转通道维度，将 B, G, R 变为 R, G, B
    image_rgb = image_planar[::-1, :, :]
    
    # 转置维度，从 (C, H, W) 变为 (H, W, C)
    image = image_rgb.transpose(1, 2, 0)
except ValueError as e:
    print(f"Reshape 失败: {e}")
    sys.exit(1)

# 4. 归一化并显示
# 对于浮点数据，简单的 min-max 归一化有时会受极值噪点影响。
# 这里使用百分位裁剪（取 1% 到 99% 的数据范围），画面效果更稳定。
p1, p99 = np.percentile(image, 1), np.percentile(image, 99)
# 加 1e-9 防止全黑或全白图像导致除以 0
image_normalized = (image - p1) / (p99 - p1 + 1e-9)
image_normalized = np.clip(image_normalized, 0.0, 1.0)

plt.imshow(image_normalized)
plt.axis('off')
plt.show()
