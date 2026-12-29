#pragma once
#include <QtWidgets>

// 按用途定义颜色，Qt 样式表、原生色板和自绘组件复用同一组值。
struct ThemePalette {
    QColor bgCanvas, bgPanel, bgTrack, bgInput;
    QColor borderSubtle, borderStrong, borderFocus, textPrimary, textMuted;
    QColor accent, accentHover, accentPressed, accentButtonText;
    QColor startMarker, endMarker, danger, dangerSoft;
    QColor bgHover, bgSelected;
};

// 全局主题控制器通过 changed 通知需要重绘的控件。
class UiTheme : public QObject {
    Q_OBJECT
    ThemePalette colors;
    bool darkMode = false;
    UiTheme();
    void apply(bool);
    bool eventFilter(QObject *, QEvent *) override;

public:
    static UiTheme &instance();
    const ThemePalette &palette() const { return colors; }
    bool dark() const { return darkMode; }
    void restore();
    void setDark(bool);
    void toggle() { setDark(!darkMode); }

signals:
    void changed();
};
