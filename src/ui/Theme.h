#pragma once
#include <QtWidgets>

struct ThemePalette {
    QColor bgCanvas, bgPanel, bgTrack, bgInput;
    QColor borderSubtle, borderStrong, borderFocus, textPrimary, textMuted;
    QColor accent, accentHover, accentPressed, accentSoft, accentButtonText;
    QColor startMarker, endMarker, danger, dangerSoft;
    QColor bgHover, bgSelected;
};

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
