#pragma once
#include "algorithms/Plan.h"
#include <QtWidgets>
#include <initializer_list>

enum class PlanningTask { Routes, Roads, Sites };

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
    QString startText() const { return from->currentText(); }
    QString endText() const { return to->currentText(); }
    QString routeLabel(Mode mode) const { return option[mode]->text(); }
    void setEndpoint(bool start, int index);
    void refreshRegions(const QStringList &names, int removed);
    void setCompact(bool compact);
    void showView(Mode, bool empty, bool busy, bool canPlayback, bool playing);
    void clearResult();
    void showMetrics(std::initializer_list<std::pair<QString, QString>>);
    void showNotice(const QString &);
    void showError(const QString &);
    bool playbackOpen() const { return toggle->isChecked(); }
    void setPlaybackOpen(bool open) { toggle->setChecked(open); }
    void resetPlayback();
    void setPlaying(bool playing);
    int frameIndex() const { return scrubber->value(); }
    bool lastFrame() const { return scrubber->value() >= scrubber->maximum(); }
    void showFrame(int index, int count, const QString &text);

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
