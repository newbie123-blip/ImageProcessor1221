#ifndef IMAGETRANSFORM_H
#define IMAGETRANSFORM_H

#include <QWidget>
#include <QImage>
#include <QLabel>
#include <QScrollArea>
#include <QString>

class ImageTransform : public QWidget
{
    Q_OBJECT

public:
    explicit ImageTransform(QWidget *parent = nullptr);

    // 檔案操作（安全載入與儲存，不直接破壞原檔）
    bool loadFromFile(const QString &filePath, QString *errorMsg = nullptr);
    bool insertOverlayImage(const QString &filePath, QString *errorMsg = nullptr);
    bool saveToFile(const QString &filePath, QString *errorMsg = nullptr);
    bool reloadFromDisk(QString *errorMsg = nullptr);

    // 影像幾何轉換
    void toggleHorizontalFlip();
    void toggleVerticalFlip();
    void setRotationAngle(double angle);
    void resetTransform();

    // 檢視縮放：只改變畫面顯示，不影響存檔內容與直方圖
    void setZoom(double factor);
    void zoomIn()  { setZoom(m_zoom * 1.25); }
    void zoomOut() { setZoom(m_zoom / 1.25); }
    double zoomFactor() const { return m_zoom; }

    // 狀態查詢
    QString filePath() const { return m_filePath; }
    QString displayTitle() const;
    bool isModified() const { return m_modified; }
    bool isHorizontalFlipped() const { return m_flipH; }
    bool isVerticalFlipped() const { return m_flipV; }
    double rotationAngle() const { return m_angle; }
    QSize imageSize() const { return m_baseImage.size(); }

    // [新增] 直方圖的唯讀統計來源：基準影像（不含鏡像與旋轉預覽）
    const QImage &sourceImage() const { return m_baseImage; }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;   // Ctrl + 滾輪縮放

signals:
    void stateChanged();

private:
    void rebuildTransformedImage();
    void updatePreviewLabel();
    void writeRecoveryBackup();

    QString m_filePath;
    QImage m_baseImage;       // 記憶體中的基準影像（含已插入的圖片）
    QImage m_renderedImage;   // 套用鏡像與旋轉後的實際輸出影像

    bool m_flipH = false;
    bool m_flipV = false;
    double m_angle = 0.0;
    double m_zoom = 1.0;      // 1.0 = 100%
    bool m_modified = false;

    QScrollArea *m_scrollArea = nullptr;
    QLabel *m_imageLabel = nullptr;
};

#endif // IMAGETRANSFORM_H
