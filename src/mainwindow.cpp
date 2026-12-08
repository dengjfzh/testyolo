#include "mainwindow.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QPainter>
#include <QUrl>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QBuffer>
#include <chrono>
#include <cmath>


static const std::vector<std::string> COCO_CLASSES = {
    "person",
    "bicycle",
    "car",
    "motorcycle",
    "airplane",
    "bus",
    "train",
    "truck",
    "boat",
    "traffic light",
    "fire hydrant",
    "stop sign",
    "parking meter",
    "bench",
    "bird",
    "cat",
    "dog",
    "horse",
    "sheep",
    "cow",
    "elephant",
    "bear",
    "zebra",
    "giraffe",
    "backpack",
    "umbrella",
    "handbag",
    "tie",
    "suitcase",
    "frisbee",
    "skis",
    "snowboard",
    "sports ball",
    "kite",
    "baseball bat",
    "baseball glove",
    "skateboard",
    "surfboard",
    "tennis racket",
    "bottle",
    "wine glass",
    "cup",
    "fork",
    "knife",
    "spoon",
    "bowl",
    "banana",
    "apple",
    "sandwich",
    "orange",
    "broccoli",
    "carrot",
    "hot dog",
    "pizza",
    "donut",
    "cake",
    "chair",
    "couch",
    "potted plant",
    "bed",
    "dining table",
    "toilet",
    "tv",
    "laptop",
    "mouse",
    "remote",
    "keyboard",
    "cell phone",
    "microwave",
    "oven",
    "toaster",
    "sink",
    "refrigerator",
    "book",
    "clock",
    "vase",
    "scissors",
    "teddy bear",
    "hair drier",
    "toothbrush",
};


// NMS
inline float iou(const Target& a, const Target& b)
{
    const float xx1 = std::max(a.x, b.x);
    const float yy1 = std::max(a.y, b.y);
    const float xx2 = std::min(a.x + a.w, b.x + b.w);
    const float yy2 = std::min(a.y + a.h, b.y + b.h);

    const float w = std::max(0.f, xx2 - xx1);
    const float h = std::max(0.f, yy2 - yy1);
    const float inter = w * h;

    const float area_a = a.w * a.h;
    const float area_b = b.w * b.h;
    const float uni    = area_a + area_b - inter;

    return (uni > 0.f) ? (inter / uni) : 0.f;
}

std::vector<Target> nms(std::vector<Target> targets, float iou_thresh)
{
    // 按 score 降序排序
    std::sort(targets.begin(), targets.end(),
              [](const Target& a, const Target& b) { return a.confidence > b.confidence; });

    std::vector<Target>  keep;
    std::vector<char> removed(targets.size(), 0);   // 抑制标记

    for (size_t i = 0; i < targets.size(); ++i) {
        if (removed[i]) continue;
        keep.push_back(targets[i]);                 // 当前最高分保留

        for (size_t j = i + 1; j < targets.size(); ++j) {
            if (removed[j]) continue;
            if (iou(targets[i], targets[j]) > iou_thresh)
                removed[j] = 1;                   // 抑制
        }
    }
    return keep;
}

std::vector<Target> multiclass_nms(const std::vector<Target>& targets,
                                float iou_thresh,
                                float score_thresh = 0.f)
{
    // 按类别分组（顺带过滤低分框）
    std::map<int, std::vector<Target>> per_class;
    for (const auto& b : targets) {
        if (b.confidence >= score_thresh)
            per_class[b.type].push_back(b);
    }

    std::vector<Target> result;
    for (auto& kv : per_class) {
        auto kept = nms(std::move(kv.second), iou_thresh);
        result.insert(result.end(), kept.begin(), kept.end());
    }
    return result;
}

// VideoWidget 实现
VideoWidget::VideoWidget(QWidget *parent) : QWidget(parent) {
    setMinimumSize(320, 240);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, Qt::black);
    setPalette(pal);
}

VideoWidget::~VideoWidget() = default;

void VideoWidget::setImage(const QImage &image) {
    m_image = image;
    update();
}

void VideoWidget::clear() {
    m_image = QImage();
    clearDetections();
    update();
}

void VideoWidget::setDetectionBoxes(const std::vector<Target> &boxes) {
    m_detectionBoxes = boxes;
    if (!m_detectionBoxes.empty()) {
        update();
    }
}

void VideoWidget::clearDetections() {
    m_detectionBoxes.clear();
    update();
}

void VideoWidget::paintEvent(QPaintEvent *event) {
    QWidget::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    if (!m_image.isNull()) {
        // 计算图像在 widget 中的实际显示区域（保持宽高比居中）
        QSize widgetSize = size();
        QSize imageSize = m_image.size();
        
        // 计算缩放比例
        float scale = std::min(static_cast<float>(widgetSize.width()) / imageSize.width(),
                               static_cast<float>(widgetSize.height()) / imageSize.height());
        
        float scaledWidth  = imageSize.width() * scale;
        float scaledHeight = imageSize.height() * scale;
        
        // 计算居中位置
        float x = (widgetSize.width() - scaledWidth) / 2;
        float y = (widgetSize.height() - scaledHeight) / 2;
        
        QRectF targetRect(x, y, scaledWidth, scaledHeight);
        painter.drawImage(targetRect,
                          m_image.scaled(targetRect.width(), targetRect.height(),
                                         Qt::KeepAspectRatio, Qt::SmoothTransformation));
        
        // 绘制检测到的边界框（红色）
        if (!m_detectionBoxes.empty()) {
            // 画NMS过滤之前的所有候选框
            QPen pen_gray(QColor(128, 128, 128), 2, Qt::SolidLine);
            painter.setPen(pen_gray);
            std::vector<QRectF> rects;
            rects.reserve(m_detectionBoxes.size());
            for ( const auto &box : m_detectionBoxes ) {
                float widgetX = x + (box.x * scale);
                float widgetY = y + (box.y * scale);
                float widgetW = box.w * scale;
                float widgetH = box.h * scale;
                QRectF boxRect(widgetX, widgetY, widgetW, widgetH);
                rects.push_back(std::move(boxRect));
            }
            painter.drawRects(rects.data(), rects.size());

            // NMS过滤
            std::vector<Target> boxes = multiclass_nms(m_detectionBoxes, 0.45f);
            QPen pen(QColor(255, 0, 0), 2, Qt::SolidLine);
            painter.setPen(pen);
            for (const auto &box : boxes) {
                // 将检测框坐标从视频空间转换到 widget 空间
                float widgetX = x + (box.x * scale);
                float widgetY = y + (box.y * scale);
                float widgetW = box.w * scale;
                float widgetH = box.h * scale;
                QRectF boxRect(widgetX, widgetY, widgetW, widgetH);
                painter.setPen(pen);
                painter.drawRect(boxRect);

                // 绘制类别标签（白色背景）
                painter.setPen(QColor(255, 255, 255));
                std::ostringstream oss;
                std::string classname = (box.type>=0 && box.type<COCO_CLASSES.size()) ? COCO_CLASSES[box.type] : "unknown";
                oss << std::fixed << std::setprecision(2) << "[" << box.type << "] " << classname << " "
                    << box.confidence << "/" << box.objectness << "/" << box.classscore;
                painter.drawText(widgetX + 1, widgetY - 2, QString::fromStdString(oss.str()));
            }
        }
    }
}

// MainWindow 实现
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_centralWidget(nullptr)
    , m_layout(nullptr)
    , m_inputWidget(nullptr)
    , m_inputLayout(nullptr)
    , m_addressInput(nullptr)
    , m_openButton(nullptr)
    , m_playPauseButton(nullptr)
    , m_videoWidget(nullptr)
    , m_statusLabel(nullptr)
    , m_formatContext(nullptr)
    , m_codecContext(nullptr)
    , m_swsContext(nullptr)
    , m_inferSws(nullptr)
    , m_videoStreamIndex(-1)
    , m_frameTimer(nullptr)
    , m_isPlaying(false)
    , m_isPaused(false)
    , m_frameStartTime(0)
    , m_frameCount(0)
    , m_env(ORT_LOGGING_LEVEL_WARNING, "testyolo")
    , m_scale(1.0)
{
    setWindowTitle("视频播放器");
    resize(800, 600);
    
    // 创建中央部件
    m_centralWidget = new QWidget(this);
    setCentralWidget(m_centralWidget);
    
    m_layout = new QVBoxLayout(m_centralWidget);
    m_centralWidget->setLayout(m_layout);
    
    // 创建输入区域（地址栏 + 按钮）
    m_inputWidget = new QWidget(m_centralWidget);
    m_inputLayout = new QHBoxLayout(m_inputWidget);
    m_inputWidget->setLayout(m_inputLayout);
    
    // 地址输入栏 - 默认宽度容纳 64 个字符
    m_addressInput = new QLineEdit(m_inputWidget);
    QFont font = m_addressInput->font();
    QFontMetrics fm(font);
    int inputWidth = fm.horizontalAdvance("X") * 64;
    m_addressInput->setMinimumWidth(inputWidth);
    m_addressInput->setPlaceholderText("输入文件路径或 URL...");
    
    // 打开按钮
    m_openButton = new QPushButton("打开文件或 URL", m_inputWidget);
    connect(m_openButton, &QPushButton::clicked, this, &MainWindow::onOpenButtonClicked);
    
    m_inputLayout->addWidget(m_addressInput);
    m_inputLayout->addWidget(m_openButton);
    m_inputLayout->setStretch(0, 1);
    
    m_layout->addWidget(m_inputWidget);
    
    // 播放/暂停按钮（初始隐藏，打开文件后显示）
    m_playPauseButton = new QPushButton("播放", m_centralWidget);
    m_playPauseButton->setEnabled(false);
    m_playPauseButton->setVisible(false);
    connect(m_playPauseButton, &QPushButton::clicked, this, &MainWindow::onPlayPauseButtonClicked);
    m_layout->addWidget(m_playPauseButton);

    // 置信度阈值滑杆
    QWidget *sliderWidget = new QWidget(m_centralWidget);
    QHBoxLayout *sliderLayout = new QHBoxLayout(sliderWidget);
    sliderWidget->setLayout(sliderLayout);

    m_confidenceSlider = new QSlider(Qt::Horizontal, sliderWidget);
    m_confidenceSlider->setMinimum(25);  // 0.25 * 100
    m_confidenceSlider->setMaximum(81);  // 0.81 * 100
    m_confidenceSlider->setValue(41);    // 默认 0.41
    m_confidenceSlider->setMinimumWidth(200);
    connect(m_confidenceSlider, &QSlider::valueChanged, this, &MainWindow::onConfidenceSliderChanged);

    m_confidenceLabel = new QLabel("置信度：0.41", sliderWidget);
    m_confidenceLabel->setMinimumWidth(80);

    sliderLayout->addWidget(new QLabel("检测阈值:"));
    sliderLayout->addWidget(m_confidenceSlider);
    sliderLayout->addWidget(m_confidenceLabel);

    m_layout->addWidget(sliderWidget);

    // 初始化置信度阈值
    m_confidenceThreshold = 0.41f;

    // 视频显示区域
    m_videoWidget = new VideoWidget(m_centralWidget);
    m_layout->addWidget(m_videoWidget, 1);
    
    // 状态标签
    m_statusLabel = new QLabel("就绪", m_centralWidget);
    m_layout->addWidget(m_statusLabel);
    
    // 创建定时器用于帧更新
    m_frameTimer = new QTimer(this);
    connect(m_frameTimer, &QTimer::timeout, this, &MainWindow::onFrameTimer);
    
    // 初始化 FFmpeg
    avformat_network_init();

    // 初始化 ONNX Runtime - 加载 YOLOX-S 目标检测模型
    m_isModelLoaded = false;
    try {

        // test
        auto providers = Ort::GetAvailableProviders();
        qDebug() << "ONNX Runtime Providers:";
        for ( const auto& ep : providers )
            qDebug() << "    " << ep;
        // test end

        // test
        auto ep_devices = m_env.GetEpDevices();
        for (const auto& device : ep_devices) {
            const char* ep_name = device.EpName();
            // 获取设备类型（CPU, GPU, NPU等）
            auto device_type = device.Device().Type(); 
            qDebug() << "EP: " << (ep_name ? ep_name : "Unknown") << ", Device Type: " << static_cast<int>(device_type);
        }
        // test end
        
        Ort::SessionOptions session_options;
        session_options.SetIntraOpNumThreads(4);
        std::string model_path = "yolox_s.onnx";
        m_session = std::make_shared<Ort::Session>(m_env, model_path.c_str(), session_options);

        // 获取输入和输出节点名称
        auto input_names = m_session->GetInputNames();
        auto output_names = m_session->GetOutputNames();
        if (input_names.empty())
            throw std::runtime_error("无法获取模型的输入节点");
        if (output_names.empty())
            throw std::runtime_error("无法获取模型的输出节点");
        m_inName  = input_names[0];
        m_outName = output_names[0];
        qDebug() << "输入节点：[" << input_names << "]";
        qDebug() << "输出节点：[" << output_names << "]";

        // 获取模型的输入形状 [N, C, H, W]
        ONNXTensorElementDataType inType = m_session->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetElementType();
        qDebug() << "输入数据类型： " << static_cast<int>(inType);
        //if ( ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT != inType )
        //    throw std::runtime_error("现在只支持float类型的输入");
        m_inShape  = m_session->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
        m_outShape = m_session->GetOutputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
        qDebug() << "输入形状： [" << m_inShape << "]";
        qDebug() << "输出形状： [" << m_outShape << "]";
        if ( m_inShape.size() != 4 || m_inShape[1] != 3 ||
             m_inShape[2] < 0 || m_inShape[3] < 0 )
            throw std::runtime_error("不支持的输入形状");
        if ( m_outShape.size() != 3 )
            throw std::runtime_error("不支持的输出形状");
        
        // 模型加载成功
        m_isModelLoaded = true;
        qWarning() << "ONNX Runtime 模型加载成功，输入节点数:" << input_names.size();
    } catch (const Ort::Exception& e) {
        // 如果模型文件不存在或加载失败，不启动检测功能
        qDebug() << "目标检测模型未加载（可选功能）:" << e.what();
    } catch (const std::exception& e) {
        qDebug() << "目标检测模型未加载（可选功能）:" << e.what();
    }
}

MainWindow::~MainWindow() {
    closeFile();
    avformat_network_deinit();
}

void MainWindow::onOpenButtonClicked() {
    QString address = m_addressInput->text().trimmed();
    
    if (address.isEmpty()) {
        // 弹出文件选择对话框
        QString filePath = QFileDialog::getOpenFileName(this, "选择视频文件", "",
            "视频文件 (*.mp4 *.avi *.mkv *.mov *.wmv *.flv *.webm);;所有文件 (*)");
        
        if (!filePath.isEmpty()) {
            m_addressInput->setText(filePath);
            openFile(filePath);
        }
    } else {
        // 使用地址栏中的路径或 URL
        openFile(address);
    }
}

bool MainWindow::openFile(const QString &path) {
    closeFile();
    
    m_statusLabel->setText("正在打开：" + path);
    
    // 打开输入流
    m_formatContext = avformat_alloc_context();
    QByteArray pathBytes = path.toUtf8();
    
    int ret = avformat_open_input(&m_formatContext, pathBytes.constData(), nullptr, nullptr);
    if (ret < 0) {
        m_statusLabel->setText("无法打开文件：" + path);
        avformat_free_context(m_formatContext);
        m_formatContext = nullptr;
        return false;
    }
    
    // 读取流信息
    ret = avformat_find_stream_info(m_formatContext, nullptr);
    if (ret < 0) {
        m_statusLabel->setText("无法找到流信息");
        avformat_close_input(&m_formatContext);
        m_formatContext = nullptr;
        return false;
    }
    
    // 查找视频流
    m_videoStreamIndex = -1;
    for (unsigned int i = 0; i < m_formatContext->nb_streams; i++) {
        if (m_formatContext->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            m_videoStreamIndex = i;
            break;
        }
    }
    
    if (m_videoStreamIndex < 0) {
        m_statusLabel->setText("未找到视频流");
        avformat_close_input(&m_formatContext);
        m_formatContext = nullptr;
        return false;
    }
    
    // 获取视频编解码器
    const AVCodecParameters *codecParams = m_formatContext->streams[m_videoStreamIndex]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(codecParams->codec_id);
    if (!codec) {
        m_statusLabel->setText("不支持的编解码器");
        avformat_close_input(&m_formatContext);
        m_formatContext = nullptr;
        return false;
    }
    
    // 创建编解码器上下文
    m_codecContext = avcodec_alloc_context3(codec);
    avcodec_parameters_to_context(m_codecContext, codecParams);
    
    ret = avcodec_open2(m_codecContext, codec, nullptr);
    if (ret < 0) {
        m_statusLabel->setText("无法打开编解码器");
        avcodec_free_context(&m_codecContext);
        avformat_close_input(&m_formatContext);
        m_formatContext = nullptr;
        return false;
    }
    
    // 创建图像转换上下文（转换为 RGB32 格式）
    // AV_PIX_FMT_RGBA: R-G-B-A（红色在前），与 QImage::Format_ARGB32 的内存布局匹配
    // FFmpeg 的 AV_PIX_FMT_xRGB/xRGBA 系列使用 xRGB/xRGBA 字节序（R 在低地址）
    m_swsContext = sws_getContext(
        m_codecContext->width, m_codecContext->height, m_codecContext->pix_fmt,
        m_codecContext->width, m_codecContext->height, AV_PIX_FMT_BGRA,
        SWS_BILINEAR, nullptr, nullptr, nullptr
    );

    // 如果需要输出 RGB24（每像素 3 字节 BGR），可以改为：
    // m_swsContext = sws_getContext(..., AV_PIX_FMT_RGB24, ...);
    
    if (!m_swsContext) {
        m_statusLabel->setText("无法创建图像转换上下文");
        closeFile();
        return false;
    }

    // 创建推理图像输入缩放上下文
    m_scale = std::min(static_cast<double>(m_inShape[2]) / m_codecContext->width,
                       static_cast<double>(m_inShape[3]) / m_codecContext->height);
    m_inferSwsSize.first  = static_cast<int>(m_codecContext->width  * m_scale);
    m_inferSwsSize.second = static_cast<int>(m_codecContext->height * m_scale);
    m_inferSws = sws_getContext(
        m_codecContext->width, m_codecContext->height, m_codecContext->pix_fmt,
        m_inferSwsSize.first, m_inferSwsSize.second, AV_PIX_FMT_BGRA,
        SWS_BILINEAR, nullptr, nullptr, nullptr
    );
    
    
    // 更新 UI
    m_statusLabel->setText(QString("已加载：%1x%2 - %3")
        .arg(m_codecContext->width)
        .arg(m_codecContext->height)
        .arg(path));
    
    m_playPauseButton->setEnabled(true);
    m_playPauseButton->setVisible(true);
    m_playPauseButton->setText("播放");
    
    // 调整窗口大小以适应视频分辨率
    int videoWidth = m_codecContext->width;
    int videoHeight = m_codecContext->height;
    int windowHeight = 600;
    int windowWidth = videoWidth * windowHeight / videoHeight;
    if (windowWidth > 1200) {
        windowWidth = 1200;
        windowHeight = videoHeight * windowWidth / videoWidth;
    }
    resize(windowWidth, windowHeight + 150);
    
    return true;
}

void MainWindow::closeFile() {
    m_isPlaying = false;
    m_isPaused = false;
    m_frameTimer->stop();
    
    if (m_swsContext) {
        sws_freeContext(m_swsContext);
        m_swsContext = nullptr;
    }
    
    if (m_codecContext) {
        avcodec_free_context(&m_codecContext);
    }
    
    if (m_formatContext) {
        avformat_close_input(&m_formatContext);
    }
    
    m_videoWidget->clear();
    m_playPauseButton->setEnabled(false);
    m_playPauseButton->setVisible(false);
    m_statusLabel->setText("已关闭");
}

AVFrame *MainWindow::decodeFrame() {
    if (!m_formatContext || !m_codecContext) {
        return nullptr;
    }

    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();

    int ret;
    while ((ret = av_read_frame(m_formatContext, packet)) >= 0) {
        if (packet->stream_index == m_videoStreamIndex) {
            ret = avcodec_send_packet(m_codecContext, packet);
            if (ret < 0) {
                av_packet_free(&packet);
                av_frame_free(&frame);
                return nullptr;
            }

            ret = avcodec_receive_frame(m_codecContext, frame);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                //av_frame_free(&frame);
            } else if (ret < 0) {
                av_packet_free(&packet);
                av_frame_free(&frame);
                return nullptr;
            } else {
                av_packet_free(&packet);
                return frame;
            }
        }
        av_packet_unref(packet);
    }

    av_packet_free(&packet);
    av_frame_free(&frame);
    return nullptr;
}

QImage MainWindow::frameToImage(const AVFrame *frame) {
    if (!frame || !m_swsContext) {
        return QImage();
    }

    int width = frame->width;
    int height = frame->height;

    // 使用 std::unique_ptr 自动管理缓冲区内存，避免内存泄漏
    auto buffer = std::make_unique<uint8_t[]>(width * height * 4);
    uint8_t *rgbPointers[1] = {buffer.get()};
    int dstStride[1] = {(int)(width * 4)};

    // 转换帧格式：YUV -> RGB
    int ret = sws_scale(m_swsContext, frame->data, frame->linesize, 0, height,
                        rgbPointers, dstStride);
    if (ret < 0) {
        return QImage();
    }

    // 创建临时 QImage，使用 Format_ARGB32（Qt6 支持的 BGRA/RGBA 格式）
    // sws_scale 输出的是 FFmpeg AV_PIX_FMT_BGRA（每像素 4 字节：B-G-R-A）
    // Qt 的 Format_ARGB32 以 BGR 字节序存储，与 FFmpeg 的 xBGR/xBGRA 约定一致
    // 注意：虽然名为"ARGB"，但 Qt 内部实际使用 ABGR 字节序（A-B-G-R），
    // 但由于 Alpha 通道通常是全透明或不透明，所以 RGB 部分需要正确匹配
    QImage temp(buffer.get(), width, height, QImage::Format_RGB32, nullptr, nullptr);

    // 关键修复：使用 copy() 进行深拷贝，确保返回的 QImage 拥有自己的数据副本
    return temp.copy();
}

void MainWindow::onPlayPauseButtonClicked() {
    if (!m_isPlaying) {
        // 开始播放
        m_isPlaying = true;
        m_isPaused = false;
        m_playPauseButton->setText("暂停");
        m_frameStartTime = av_gettime_relative();
        m_frameCount = 0;
        m_frameTimer->start(33); // 约 30 FPS
        onFrameTimer();
    } else if (m_isPaused) {
        // 恢复播放
        m_isPaused = false;
        m_playPauseButton->setText("暂停");
        m_frameTimer->start(33);
    } else {
        // 暂停播放
        m_isPaused = true;
        m_playPauseButton->setText("继续");
        m_frameTimer->stop();
    }
}

void MainWindow::onConfidenceSliderChanged(int value) {
    m_confidenceThreshold = value / 100.0f;
    m_confidenceLabel->setText(QString("置信度：%1").arg(m_confidenceThreshold, 0, 'f', 2));
}

void MainWindow::onFrameTimer() {
    if (!m_isPlaying || m_isPaused) {
        return;
    }

    AVFrame *frame = decodeFrame();
    if (frame) {
        QImage image = frameToImage(frame);
        if (!image.isNull()) {
            m_videoWidget->setImage(image);

            // 调用 ONNX Runtime 进行目标检测推理
            auto detections = runInference(frame, m_confidenceThreshold);
            m_videoWidget->setDetectionBoxes(detections);

            // 更新状态标签显示检测结果
            if (!detections.empty()) {
                m_statusLabel->setText(QString("播放中 - FPS: %1 - 检测到：%2 个目标")
                    .arg(m_frameCount / 30)
                    .arg(detections.size()));
            } else if (m_isModelLoaded) {
                int64_t currentTime = av_gettime_relative();
                double elapsed = (currentTime - m_frameStartTime) / 1000000.0;
                if (elapsed > 0) {
                    double fps = m_frameCount / elapsed;
                    m_statusLabel->setText(QString("播放中 - FPS: %1").arg(fps, 0, 'f', 1));
                } else {
                    m_statusLabel->setText("播放中");
                }
            }
        }
        av_frame_free(&frame);
        m_frameCount++;
    } else if (m_isModelLoaded) {
        int64_t currentTime = av_gettime_relative();
        double elapsed = (currentTime - m_frameStartTime) / 1000000.0;
        if (elapsed > 0) {
            double fps = m_frameCount / elapsed;
            m_statusLabel->setText(QString("播放中 - FPS: %1").arg(fps, 0, 'f', 1));
        } else {
            m_statusLabel->setText("播放中");
        }
    } else {
        m_statusLabel->setText("就绪");
    }
}


inline float sigmoid(float x) noexcept {
    // 分支处理，避免 exp() 溢出
    if (x >= 0.0f) {
        const float e = std::exp(-x);   // x>=0 时 -x<=0，exp 结果在 (0,1]
        return 1.0f / (1.0f + e);
    } else {
        const float e = std::exp(x);    // x<0 时 x<0，exp 结果在 (0,1)
        return e / (1.0f + e);
    }
}

// ONNX Runtime 目标检测推理 - 将图像预处理并运行推理，返回后处理后的边界框
std::vector<Target>
MainWindow::runInference(AVFrame *frame, float confThreshold)
{
    if ( !m_isModelLoaded ) {
        return {};
    }

    try {

        // 先进行缩放，以适应输入形状
        int width  = m_inferSwsSize.first;
        int height = m_inferSwsSize.second;
        // 使用 std::unique_ptr 自动管理缓冲区内存，避免内存泄漏
        auto buffer = std::make_unique<uint8_t[]>(width * height * 4);
        uint8_t *rgbPointers[1] = {buffer.get()};
        int dstStride[1] = {(int)(width * 4)};
        // 转换帧格式：YUV -> RGB
        int ret = sws_scale(m_inferSws, frame->data, frame->linesize, 0, m_codecContext->height,
                            rgbPointers, dstStride);
        if (ret < 0) {
            qWarning() << "call sws_scale failed! ret=" << ret;
            return {};
        }
        // test
        if ( false ) {
            static uint32_t idx = 0;
            std::ostringstream oss;
            oss << "infer_" << width << "x" << height << "_" << ++idx << ".rgba";
            std::ofstream(oss.str(), std::ios::binary)
                    .write(reinterpret_cast<const char*>(buffer.get()), width*height*4);
        }
        // test end

        // 然后将像素转换成float格式，并填充灰边（保持长宽比）
        // 输入格式：`(1, 3, H, W)` f32: the image resized with its aspect
        //   ratio kept (bilinear) to fit `W × H`, placed at the top left, the rest
        //   filled with 114. Channels are **BGR**, values 0–255, not normalized.
        // 参考：https://docs.rs/visloc-objects/0.4.0/src/visloc_objects/yolox.rs.html
        size_t numPixels = m_inShape[2] * m_inShape[3];
        std::vector<float> inputData(m_inShape[0] * m_inShape[1] * numPixels);
        for ( int h = 0; h < m_inShape[2]; h++ ) {
            for ( int w = 0; w < m_inShape[3]; w++ ) {
                if ( w < m_inferSwsSize.first && h < m_inferSwsSize.second ) {
                    uint8_t *bgra = buffer.get() + (width * 4) * h + (w * 4);
                    inputData[numPixels*0 + m_inShape[3]*h + w] = static_cast<float>(bgra[0]); // B 通道
                    inputData[numPixels*1 + m_inShape[3]*h + w] = static_cast<float>(bgra[1]); // G 通道
                    inputData[numPixels*2 + m_inShape[3]*h + w] = static_cast<float>(bgra[2]); // R 通道
                } else {
                    inputData[numPixels*0 + m_inShape[3]*h + w] = 114.0f;
                    inputData[numPixels*1 + m_inShape[3]*h + w] = 114.0f;
                    inputData[numPixels*2 + m_inShape[3]*h + w] = 114.0f;
                }
            }
        }
        // test
        if ( false ) {
            static uint32_t idx = 0;
            std::ostringstream oss;
            oss << "infer_" << m_inShape[3] << "x" << m_inShape[2] << "_" << ++idx << ".f32";
            std::ofstream(oss.str(), std::ios::binary)
                    .write(reinterpret_cast<const char*>(inputData.data()), inputData.size()*4);
        }
        // test end

        // 创建输入tensor
        Ort::MemoryInfo memoryInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        Ort::Value input_tensor = Ort::Value::CreateTensor<float>(memoryInfo, inputData.data(), inputData.size(), m_inShape.data(), m_inShape.size());

        // 运行推理
        const char *input_names[] = {m_inName.c_str()};
        const char *output_names[] = {m_outName.c_str()};
        auto output_tensors = m_session->Run(
            Ort::RunOptions{},
            input_names, &input_tensor, 1,
            output_names, 1
        );

        // 解析输出张量获取检测结果
        std::vector<Target> boxes;
        if ( output_tensors.empty() ) {
            qWarning() << "Ort::Session::Run return empty result!";
            return {};
        }
        auto& output_tensor = output_tensors[0];
        std::vector<int64_t> out_shape = output_tensor.GetTensorTypeAndShapeInfo().GetShape();
        if ( out_shape.size() != 3 || out_shape[0] != 1 || out_shape[1] != 8400 || out_shape[2] != 85 ) {
            qWarning() << "Unexpected shape: [" << out_shape << "], expect [1,8400,85]";
            return {};
        }
        const float *out_buf = output_tensor.GetTensorData<float>();
        if ( !out_buf ) {
            qWarning() << "Can not get tensor data!";
            return {};
        }

        // test: save output tensor
        if ( false ) {
            static uint32_t idx = 0;
            std::ostringstream oss;
            oss << "output_" << ++idx << ".f32";
            std::ofstream(oss.str(), std::ios::binary)
                    .write(reinterpret_cast<const char*>(out_buf), out_shape[1] * out_shape[2] * 4);
            // Also save detection boxes for verification
            qDebug() << "Output tensor saved to" << oss.str().c_str();
        }
        // test end

        // 三个尺度的 stride 与网格尺寸
        const int   strides[3] = {8, 16, 32};
        int grid_w[3], grid_h[3], area[3];
        for (int k = 0; k < 3; ++k) {
            grid_w[k] = m_inShape[3] / strides[k];
            grid_h[k] = m_inShape[2] / strides[k];
            area[k]   = grid_w[k] * grid_h[k];   // 640: 6400, 1600, 400
        }
        for ( int k = 0, off = 0; k < 3; off+=area[k++] ) {
            for ( int i = 0; (off + i) < out_shape[1] && i < area[k]; i++ ) {
                const float *row = out_buf + out_shape[2]*(off+i);
                int gy = i / grid_w[k];
                int gx = i % grid_w[k];
                float cx = (row[0] + gx) * strides[k];
                float cy = (row[1] + gy) * strides[k];
                float w = std::exp(row[2]) * strides[k];
                float h = std::exp(row[3]) * strides[k];
                float objectness = sigmoid(row[4]);
                // find class with max score
                float class_score_max = 0.0f;
                int class_id = -1;
                for ( int c = 0; c < (out_shape[2]-5); c++ ) {
                    float class_score = sigmoid(row[5+c]);
                    if ( class_score > class_score_max ) {
                        class_score_max = class_score;
                        class_id = c;
                    }
                }
                float confidence = objectness * class_score_max;
                if ( confidence < confThreshold )
                    continue;
                float ix = (cx - w/2) / m_scale;
                float iy = (cy - h/2) / m_scale;
                float iw = w / m_scale;
                float ih = h / m_scale;
                boxes.emplace_back(Target{ix, iy, iw, ih, class_id, confidence, objectness, class_score_max});
            }
        }
        qDebug() << "检测到 " << boxes.size() << " 个物体";
        return boxes;

    } catch (const Ort::Exception& e) {
        qWarning() << "ONNX Runtime 推理错误:" << e.what();
        return {};
    } catch (const std::exception& e) {
        qWarning() << "ONNX Runtime 推理错误:" << e.what();
        return {};
    }
}


