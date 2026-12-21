#ifndef HISTOGRAMWINDOW_H
#define HISTOGRAMWINDOW_H

#include <QWidget>
#include <QImage>
#include <QString>
#include <array>

class QLabel;

// 灰階直方圖視窗：
//   calcHist()      只負責「計數」（唯讀來源 QImage）
//   drawHistogram() 只負責「繪圖」（回傳獨立的圖表 QImage）
//   setImage()      把兩者接起來，再交給 QLabel 顯示
class HistogramWindow : public QWidget
{
    Q_OBJECT

public:
    using Bins = std::array<int, 256>;      // bins[g] = 灰階值為 g 的像素數

    explicit HistogramWindow(QWidget *parent = nullptr);

    // 重用同一個視窗：每次呼叫都會重新統計並刷新畫面
    void setImage(const QImage &source, const QString &name);

    // 每次呼叫都從 256 個 0 開始（不會殘留上一張圖的次數）
    static Bins calcHist(const QImage &source);

    // 在獨立 QImage 上畫出 256 根柱；全部為 0 時只畫座標軸
    static QImage drawHistogram(const Bins &bins);

private:
    QLabel *m_chartLabel = nullptr;
    QLabel *m_infoLabel = nullptr;
};

#endif // HISTOGRAMWINDOW_H
