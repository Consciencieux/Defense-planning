#pragma once
#include "Controls.h"
#include "Theme.h"
#include "Icons.h"

namespace Ui {
inline void elevate(QWidget *widget, int radius = 22) {
    auto *shadow = new QGraphicsDropShadowEffect(widget);
    shadow->setBlurRadius(radius);
    shadow->setOffset(0, 3);
    shadow->setColor(QColor(22, 32, 52, 47));
    widget->setGraphicsEffect(shadow);
}

inline void glyph(QPushButton *button, LineIcon icon) {
    auto update = [=] {
        auto &c = UiTheme::instance().palette();
        button->setIcon(lineIcon(icon, button->isChecked() ? c.accent : c.textMuted));
    };
    QObject::connect(button, &QPushButton::toggled, button, update);
    QObject::connect(&UiTheme::instance(), &UiTheme::changed, button, update);
    update();
}

inline QPushButton *themeButton() {
    auto *theme = button("", "iconButton");
    theme->setFixedSize(28, 28);
    auto update = [theme] {
        auto &t = UiTheme::instance();
        theme->setIcon(lineIcon(t.dark() ? LineIcon::Sun : LineIcon::Moon, t.palette().textMuted));
        theme->setToolTip(t.dark() ? "切换浅色模式" : "切换深色模式");
        theme->setAccessibleName(theme->toolTip());
    };
    update();
    QObject::connect(theme, &QPushButton::clicked, theme, [] { UiTheme::instance().toggle(); });
    QObject::connect(&UiTheme::instance(), &UiTheme::changed, theme, update);
    return theme;
}

inline QHBoxLayout *identity() {
    auto *row = new QHBoxLayout;
    row->setSpacing(9);
    auto *logo = label();
    logo->setPixmap(lineIcon(LineIcon::Map, Qt::white).pixmap(QSize(28, 28), qApp->devicePixelRatio()));
    row->addWidget(logo);
    row->addWidget(label("大周防务", "appTitle"));
    row->addStretch();
    row->addWidget(themeButton());
    return row;
}
} // namespace Ui
