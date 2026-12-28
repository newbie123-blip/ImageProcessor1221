#include "imagetransform.h"

#include <QVBoxLayout>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>
#include <QTransform>
#include <QSaveFile>
#include <QStandardPaths>
#include <QDir>
#include <QScrollBar>
#include <QWheelEvent>
#include <QtMath>

ImageTransform::ImageTransform(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setAlignment(Qt::AlignCenter);
    m_scrollArea->setBackgroundRole(QPalette::Dark);
    m_scrollArea->setWidgetResizable(false);

    m_imageLabel = new QLabel(this);
    m_imageLabel->setAlignment(Qt::AlignCenter);
    m_scrollArea->setWidget(m_imageLabel);
    m_scrollArea->viewport()->installEventFilter(this);
    m_imageLabel->installEventFilter(this);

    layout->addWidget(m_scrollArea);
}

bool ImageTransform::loadFromFile(const QString &filePath, QString *errorMsg)
{
    QFileInfo info(filePath);
    if (!info.exists() || !info.isFile()) {
        if (errorMsg) *errorMsg = QStringLiteral("找不到指定的檔案，或該路徑不是有效檔案。");
        return false;
    }

    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    QImage loaded = reader.read();

    if (loaded.isNull()) {
        if (errorMsg) {
            *errorMsg = QStringLiteral("無法開啟檔案（可能已損毀或格式不支援）：\n%1")
                            .arg(reader.errorString());
        }
        return false;
    }

    m_filePath = info.absoluteFilePath();
    m_baseImage = loaded.convertToFormat(QImage::Format_ARGB32);
    m_flipH = false;
    m_flipV = false;
    m_angle = 0.0;
    m_zoom = 1.0;
    m_modified = false;

    rebuildTransformedImage();
    emit stateChanged();
    return true;
}

bool ImageTransform::insertOverlayImage(const QString &filePath, QString *errorMsg)
{
    if (m_baseImage.isNull()) {
        if (errorMsg) *errorMsg = QStringLiteral("目前分頁沒有底圖，請先開啟一張圖片。");
        return false;
    }

    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    QImage overlay = reader.read();

    if (overlay.isNull()) {
        if (errorMsg) {
            *errorMsg = QStringLiteral("要插入的圖片無法讀取：\n%1").arg(reader.errorString());
        }
        return false;
    }

    // 先將目前的鏡像與旋轉烘焙成新的底圖，再把插入的圖片疊加到中央
    rebuildTransformedImage();
    QImage composed = m_renderedImage.convertToFormat(QImage::Format_ARGB32);

    QImage scaledOverlay = overlay;
    if (overlay.width() > composed.width() || overlay.height() > composed.height()) {
        scaledOverlay = overlay.scaled(composed.size() * 0.5,
                                       Qt::KeepAspectRatio,
                                       Qt::SmoothTransformation);
    }

    QPainter painter(&composed);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    int x = (composed.width() - scaledOverlay.width()) / 2;
    int y = (composed.height() - scaledOverlay.height()) / 2;
    painter.drawImage(x, y, scaledOverlay);
    painter.end();

    m_baseImage = composed;
    m_flipH = false;
    m_flipV = false;
    m_angle = 0.0;
    m_modified = true;

    rebuildTransformedImage();
    writeRecoveryBackup();
    emit stateChanged();
    return true;
}

bool ImageTransform::saveToFile(const QString &filePath, QString *errorMsg)
{
    if (m_renderedImage.isNull()) {
        if (errorMsg) *errorMsg = QStringLiteral("沒有可儲存的影像內容。");
        return false;
    }

    QFileInfo info(filePath);
    QString suffix = info.suffix().toLower();
    if (suffix.isEmpty()) {
        suffix = QStringLiteral("png");
    }

    // 使用 QSaveFile 進行原子寫入，失敗時保留原檔不受損
    QSaveFile saveFile(filePath);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        if (errorMsg) {
            *errorMsg = QStringLiteral("無法寫入目標檔案（請確認權限或檔案是否被其他程式佔用）：\n%1")
                            .arg(saveFile.errorString());
        }
        return false;
    }

    QImageWriter writer(&saveFile, suffix.toUtf8());
    if (!writer.write(m_renderedImage)) {
        saveFile.cancelWriting();
        if (errorMsg) {
            *errorMsg = QStringLiteral("影像編碼寫入失敗，原檔案已完整保留未受影響：\n%1")
                            .arg(writer.errorString());
        }
        return false;
    }

    if (!saveFile.commit()) {
        if (errorMsg) {
            *errorMsg = QStringLiteral("提交儲存檔案失敗，原檔案未受影響：\n%1")
                            .arg(saveFile.errorString());
        }
        return false;
    }

    m_filePath = info.absoluteFilePath();
    m_modified = false;
    emit stateChanged();
    return true;
}

bool ImageTransform::reloadFromDisk(QString *errorMsg)
{
    if (m_filePath.isEmpty()) {
        if (errorMsg) *errorMsg = QStringLiteral("此分頁尚未對應磁碟檔案，無法重新載入。");
        return false;
    }
    return loadFromFile(m_filePath, errorMsg);
}

void ImageTransform::toggleHorizontalFlip()
{
    if (m_baseImage.isNull()) return;
    m_flipH = !m_flipH;
    m_modified = true;
    rebuildTransformedImage();
    writeRecoveryBackup();
    emit stateChanged();
}

void ImageTransform::toggleVerticalFlip()
{
    if (m_baseImage.isNull()) return;
    m_flipV = !m_flipV;
    m_modified = true;
    rebuildTransformedImage();
    writeRecoveryBackup();
    emit stateChanged();
}

void ImageTransform::setRotationAngle(double angle)
{
    if (m_baseImage.isNull()) return;
    if (qFuzzyCompare(m_angle, angle)) return;

    m_angle = angle;
    m_modified = true;
    rebuildTransformedImage();
    writeRecoveryBackup();
    emit stateChanged();
}

void ImageTransform::resetTransform()
{
    if (m_baseImage.isNull()) return;
    m_flipH = false;
    m_flipV = false;
    m_angle = 0.0;
    m_modified = true;
    rebuildTransformedImage();
    writeRecoveryBackup();
    emit stateChanged();
}

QString ImageTransform::displayTitle() const
{
    QString baseName = m_filePath.isEmpty()
    ? QStringLiteral("未命名圖片")
    : QFileInfo(m_filePath).fileName();
    return m_modified ? (baseName + QStringLiteral(" *")) : baseName;
}

void ImageTransform::rebuildTransformedImage()
{
    if (m_baseImage.isNull()) {
        m_renderedImage = QImage();
        updatePreviewLabel();
        return;
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    Qt::Orientations orient;
    if (m_flipH) orient |= Qt::Horizontal;
    if (m_flipV) orient |= Qt::Vertical;
    QImage img = (orient != Qt::Orientations()) ? m_baseImage.flipped(orient) : m_baseImage;
#else
    QImage img = m_baseImage.mirrored(m_flipH, m_flipV);
#endif

    if (!qFuzzyIsNull(m_angle)) {
        QTransform transform;
        transform.rotate(m_angle);
        img = img.transformed(transform, Qt::SmoothTransformation);
    }

    m_renderedImage = img;
    updatePreviewLabel();
}

void ImageTransform::updatePreviewLabel()
{
    if (m_renderedImage.isNull()) {
        m_imageLabel->clear();
        m_imageLabel->resize(0, 0);
        return;
    }
    QPixmap pix = QPixmap::fromImage(m_renderedImage);
    if (!qFuzzyCompare(m_zoom, 1.0)) {
        // 放大用最近鄰（看得清楚像素），縮小用平滑取樣
        pix = pix.scaled(pix.size() * m_zoom, Qt::IgnoreAspectRatio,
                         m_zoom > 1.0 ? Qt::FastTransformation : Qt::SmoothTransformation);
    }
    m_imageLabel->setPixmap(pix);
    m_imageLabel->resize(pix.size());
}

void ImageTransform::setZoom(double factor)
{
    if (m_renderedImage.isNull()) return;

    // 上限 800%；大圖再限制放大後約 6400 萬像素，避免記憶體爆掉
    const double pixels = double(m_renderedImage.width()) * m_renderedImage.height();
    const double maxZoom = qBound(1.0, qSqrt(64e6 / pixels), 256.0);
    factor = qBound(0.1, factor, maxZoom);
    if (qFuzzyCompare(m_zoom, factor)) return;

    // 記住目前畫面中心，縮放後停在同一個位置
    QScrollBar *h = m_scrollArea->horizontalScrollBar();
    QScrollBar *v = m_scrollArea->verticalScrollBar();
    const QSize view = m_scrollArea->viewport()->size();
    const double ratio = factor / m_zoom;
    const double cx = (h->value() + view.width() / 2.0) * ratio;
    const double cy = (v->value() + view.height() / 2.0) * ratio;

    m_zoom = factor;
    updatePreviewLabel();
    h->setValue(qRound(cx - view.width() / 2.0));
    v->setValue(qRound(cy - view.height() / 2.0));
    emit stateChanged();
}

bool ImageTransform::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == m_scrollArea->viewport() || watched == m_imageLabel)
        && event->type() == QEvent::Wheel) {
        auto *wheel = static_cast<QWheelEvent *>(event);
        if (wheel->modifiers() & Qt::ControlModifier) {
            if (wheel->angleDelta().y() > 0) zoomIn();
            else if (wheel->angleDelta().y() < 0) zoomOut();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ImageTransform::writeRecoveryBackup()
{
    if (m_renderedImage.isNull()) return;
    QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QDir dir(tempDir);
    QString safeName = m_filePath.isEmpty()
                           ? QStringLiteral("unsaved_session")
                           : QFileInfo(m_filePath).completeBaseName();
    QString backupPath = dir.filePath(QStringLiteral("ImageProcessor_recovery_%1.png").arg(safeName));
    m_renderedImage.save(backupPath, "PNG");
}
