#pragma once
#include "Controls.h"
#include "Theme.h"
#include <QSvgRenderer>

namespace Ui {
// 从内嵌 SVG 生成图标，使用 SourceIn 给实际图形区域着色。
inline QIcon lineIcon(const QString &name, const QColor &color) {
    QSvgRenderer svg(":/resources/icons/" + name + ".svg");
    QPixmap image(svg.defaultSize() * 4);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    svg.render(&painter);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(image.rect(), color);
    painter.end();
    return QIcon(image);
}

// 图标随按钮选中状态和全局主题刷新。
inline void glyph(QPushButton *button, QString icon) {
    auto update = [=] {
        auto &c = UiTheme::instance().palette();
        button->setIcon(lineIcon(icon, button->isChecked() ? c.accent : c.textMuted));
    };
    QObject::connect(button, &QPushButton::toggled, button, update);
    QObject::connect(&UiTheme::instance(), &UiTheme::changed, button, update);
    update();
}

inline QPushButton *themeButton() { // 创建随主题变化刷新图标的切换按钮。
    auto *theme = button("", "iconButton");
    theme->setFixedSize(28, 28);
    auto update = [theme] {
        auto &t = UiTheme::instance();
        theme->setIcon(lineIcon(t.dark() ? "sun" : "moon", t.palette().textMuted));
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
    logo->setPixmap(QIcon(":/resources/icons/map.svg").pixmap(QSize(28, 28), qApp->devicePixelRatio()));
    row->addWidget(logo);
    row->addWidget(label("大周防务", "appTitle"));
    row->addStretch();
    return row;
}
} // namespace Ui
