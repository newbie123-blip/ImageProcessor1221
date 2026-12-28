#ifndef IMAGEPROCESSOR_H
#define IMAGEPROCESSOR_H

#include <QMainWindow>
#include <QTabWidget>
#include <QDockWidget>
#include <QPushButton>
#include <QSlider>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QAction>
#include <QPointer>
#include <QEvent>

class ImageTransform;
class HistogramWindow;   // [新增]

class ImageProcessor : public QMainWindow
{
    Q_OBJECT

public:
    explicit ImageProcessor(QWidget *parent = nullptr);
    ~ImageProcessor() override;

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;   // [新增]

private slots:
    void onOpenFile();
    void onInsertImage();
    void onSaveFile();
    void onSaveFileAs();
    void onReloadFile();

    void onTabChanged(int index);
    void onTabCloseRequested(int index);
    void updateCurrentTabUI();

    void onFlipHorizontal();
    void onFlipVertical();
    void onAngleSliderChanged(int value);
    void onAngleSpinChanged(double value);
    void onRotateLeft90();
    void onRotateRight90();
    void onResetTransform();

    void onSwitchToIntegratedView();
    void onSwitchToImageOnlyView();
    void onToggleFloatingControlWindow(bool floating);

    void onZoomIn();
    void onZoomOut();
    void onZoomReset();

    void showHistogram();   // [新增] 開啟（或重用）直方圖視窗

private:
    void setupMenusAndToolbars();
    void setupControlDock();
    void setupMouseStatusBar();        // [新增]
    void installMouseTracker(QWidget *target); // [新增]
    void saveWindowLayoutState();
    void restoreWindowLayoutState();
    ImageTransform *currentPage() const;
    bool maybeSaveTab(int index);
    void refreshHistogram(bool force = false);   // [新增]

    QTabWidget *m_tabWidget = nullptr;
    QDockWidget *m_controlDock = nullptr;

    QAction *m_actOpen = nullptr;
    QAction *m_actInsert = nullptr;
    QAction *m_actSave = nullptr;
    QAction *m_actSaveAs = nullptr;
    QAction *m_actReload = nullptr;

    QAction *m_actViewIntegrated = nullptr;
    QAction *m_actViewImageOnly = nullptr;
    QAction *m_actFloatingControls = nullptr;
    QAction *m_actHistogram = nullptr;           // [新增]

    QAction *m_actZoomIn = nullptr;
    QAction *m_actZoomOut = nullptr;
    QAction *m_actZoomReset = nullptr;

    QPushButton *m_btnFlipH = nullptr;
    QPushButton *m_btnFlipV = nullptr;
    QSlider *m_angleSlider = nullptr;
    QDoubleSpinBox *m_angleSpin = nullptr;
    QPushButton *m_btnRotLeft90 = nullptr;
    QPushButton *m_btnRotRight90 = nullptr;
    QPushButton *m_btnReset = nullptr;
    QLabel *m_infoLabel = nullptr;

    // [新增] 狀態列滑鼠座標顯示
    QLabel *m_mouseTitleLabel = nullptr;
    QLabel *m_mousePosLabel = nullptr;

    // [新增] 直方圖視窗由主視窗管理並重用
    HistogramWindow *m_histWindow = nullptr;
    QPointer<ImageTransform> m_histPage;   // 目前直方圖對應的分頁
    qint64 m_histKey = 0;                  // 來源影像的 cacheKey，用來判斷內容是否改變
};

#endif // IMAGEPROCESSOR_H