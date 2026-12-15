#pragma once
#include "map/Atlas.h"
#include <QtWidgets>
#include <thread>

enum Kind { Regions, Roads, Users, Logs };
class Window : public QDialog {
    Store &db;
    Atlas *atlas = nullptr;
    QComboBox *mode, *from, *to;
    QWidget *side;
    QLabel *weights;
    QScrollArea *scroll;
    QListWidget *choices;
    QLabel *summary, *detail, *legend, *method;
    QPushButton *solve, *play, *next;
    QTimer timer;
    Result result;
    int frame = -1;
    bool pickStart = true;
    std::jthread worker;
    int generation = 0;
    Mode current() const { return Mode(mode->currentIndex()); }
    QWidget *planning();
    QWidget *manage(Kind);
    bool edit(Kind, int);
    void resetMap();
    void clearPlan();
    void compute();
    void render(int);
    void step();
    bool persist(Store, QString);

  public:
    explicit Window(Store &);
};
inline QPushButton *button(QString text, QString style = {}) {
    auto b = new QPushButton(text);
    b->setObjectName(style);
    b->setAutoDefault(false);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}
