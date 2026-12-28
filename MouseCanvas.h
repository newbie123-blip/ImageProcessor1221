#ifndef MOUSECANVAS_H
#define MOUSECANVAS_H

#include <QWidget>
#include <QImage>

class QLabel;
class QPlainTextEdit;

// 畫布：3x2 測試影像，左上角在 (20,10)，每格 40x40
class MouseCanvas : public QWidget
{
    Q_OBJECT

public:
    explicit MouseCanvas(QWidget *parent = nullptr);

signals:
    void statusChanged(const QString &text);
    void logged(const QString &type, const QString &line);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void showPixel(const QPointF &pos);
    void writeLog(const QString &type, QMouseEvent *event);

    QImage m_image;   // 3x2 原圖
};

// 測試視窗：畫布 + 狀態列文字 + 事件日誌
class MouseTestWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MouseTestWindow(QWidget *parent = nullptr);

private:
    void appendLog(const QString &type, const QString &line);

    QLabel *m_status = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QString m_lastType;
};

#endif // MOUSECANVAS_H
