#pragma once
#include "system/Records.h"
#include <QtWidgets>
#include <initializer_list>

enum class PlanningTask { Routes,
                          Roads,
                          Sites };

// 任务面板维护控件和显示状态，通过信号向 PlanningPage 提交用户操作。
class PlanningPanel : public QFrame {
    Q_OBJECT
    QVBoxLayout *railLayout;
    QButtonGroup *tasks;
    QWidget *inputs, *metrics, *player;
    QComboBox *from, *to;
    QPushButton *emptyAction, *cancelSearch, *play, *nextStep, *toggle;
    QLabel *summary, *method, *message;
    QSlider *scrubber;
    QPushButton *option[3]{};
    QLabel *metricLabel[3]{}, *value[3]{};
    Mode shownMode = Distance;

    void buildRouteInputs(QVBoxLayout *);
    void buildMetrics(QVBoxLayout *);
    void buildPlayback(QVBoxLayout *);
    void updatePlaybackButton();

public:
    explicit PlanningPanel(QWidget *parent = nullptr);
    PlanningTask task() const { return PlanningTask(tasks->checkedId()); }
    void openRoutes() { tasks->button(int(PlanningTask::Routes))->click(); }
    int startIndex() const { return from->currentIndex(); }
    int endIndex() const { return to->currentIndex(); }
    void setEndpoint(bool start, int index);                    // 设置起点或终点下拉框的选中项。
    void refreshRegions(const QStringList &names, int removed); // 重建地域选项，按删除下标修正原有选择。
    void setCompact(bool compact);
    void showView(Mode, bool empty, bool busy, bool canPlayback, bool playing); // 按任务及计算状态控制面板各区域的显示。
    void clearResult();
    void showMetrics(std::initializer_list<std::pair<QString, QString>>); // 显示当前任务的名称与数值指标。
    void showNotice(const QString &);
    void showError(const QString &);
    bool playbackOpen() const { return toggle->isChecked(); }
    void setPlaybackOpen(bool open) { toggle->setChecked(open); }
    void resetPlayback();          // 关闭回放面板且不触发回放切换信号。
    void setPlaying(bool playing); // 更新自动回放按钮显示。
    int frameIndex() const { return scrubber->value(); }
    bool lastFrame() const { return scrubber->value() >= scrubber->maximum(); }
    void showFrame(int index, int count, const QString &text); // 同步进度条、当前帧及说明，避免触发回放信号。

signals:
    void taskChanged(PlanningTask);
    void routeChanged(Mode);
    void endpointsChanged();
    void addRegionRequested();
    void cancelRequested();
    void playbackToggled(bool);
    void frameRequested(int);
    void stepRequested();
    void playRequested();
};
