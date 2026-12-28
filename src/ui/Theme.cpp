#include "Theme.h"
#include "Icons.h"

namespace {
class ComboDelegate : public QStyledItemDelegate {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        const auto &c = UiTheme::instance().palette();
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const bool enabled = bool(index.flags() & Qt::ItemIsEnabled);
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
        if (selected || hovered) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(selected ? c.bgSelected : c.bgHover);
            painter->drawRoundedRect(option.rect.adjusted(3, 1, -3, -1), 4, 4);
        }
        QFont font = painter->font();
        font.setWeight(QFont::Normal);
        font.setPixelSize(13);
        painter->setFont(font);
        painter->setPen(enabled ? c.textPrimary : c.textMuted);
        const QString text = index.data(Qt::DisplayRole).toString();
        const QRectF textRect = option.rect.adjusted(10, 0, -10, 0);
        painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                          painter->fontMetrics().elidedText(text, Qt::ElideRight, int(textRect.width())));
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return QSize(120, 30); }
};

void styleComboView(QComboBox *combo) {
    if (!combo || !combo->view()) return;
    if (dynamic_cast<ComboDelegate *>(combo->view()->itemDelegate())) return;
    combo->view()->setItemDelegate(new ComboDelegate(combo->view()));
}

ThemePalette lightPalette() {
    return {"#EFEFEF", "#FFFFFF", "#F2F2F2", "#FFFFFF", "#E3E3E3", "#D0D0D0", "#4B83F1",
            "#202020", "#5C5C5C", "#1661D5", "#0C53BA", "#0746A5", "#E5EFFF", "#FFFFFF",
            "#0575FF", "#E73E43", "#B9382C", "#FCECE9", "#F4F4F4", "#E6E6E6"};
}
ThemePalette darkPalette() {
    return {"#1C1C1C", "#161616", "#242424", "#282828", "#303030", "#3E3E3E", "#85AEFF",
            "#F2F2F2", "#A8A8A8", "#86B6FF", "#99C3FF", "#B7D3FF", "#253C60", "#131E30",
            "#54AEFF", "#FF5F65", "#FF8888", "#482E34", "#2C2C2C", "#2E2E2E"};
}
QString styleIcon(const QString &name, Ui::LineIcon icon, const QColor &color) {
    static QTemporaryDir cache(QDir::tempPath() + "/Dazhou-theme-XXXXXX");
    if (!cache.isValid()) return {};
    const QString path = cache.filePath(name + ".png");
    if (QFile::exists(path)) return path;
    QPixmap image(64, 64);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    Ui::drawLineIcon(&painter, QRectF(0, 0, 64, 64), icon, color);
    painter.end();
    return image.save(path) ? QDir::fromNativeSeparators(path) : QString();
}

QPalette applicationPalette(const ThemePalette &c) {
    QPalette palette;
    palette.setColor(QPalette::Window, c.bgCanvas);
    palette.setColor(QPalette::WindowText, c.textPrimary);
    palette.setColor(QPalette::Base, c.bgInput);
    palette.setColor(QPalette::AlternateBase, c.bgTrack);
    palette.setColor(QPalette::Text, c.textPrimary);
    palette.setColor(QPalette::Button, c.bgPanel);
    palette.setColor(QPalette::ButtonText, c.textPrimary);
    palette.setColor(QPalette::Highlight, c.bgSelected);
    palette.setColor(QPalette::HighlightedText, c.textPrimary);
    palette.setColor(QPalette::PlaceholderText, c.textMuted);
    palette.setColor(QPalette::ToolTipBase, c.bgPanel);
    palette.setColor(QPalette::ToolTipText, c.textPrimary);
    palette.setColor(QPalette::Link, c.accent);
    palette.setColor(QPalette::BrightText, c.danger);
    for (auto group : {QPalette::Disabled, QPalette::Inactive}) {
        palette.setColor(group, QPalette::WindowText, c.textMuted);
        palette.setColor(group, QPalette::Text, c.textMuted);
        palette.setColor(group, QPalette::ButtonText, c.textMuted);
    }
    return palette;
}
} // namespace

UiTheme::UiTheme() {
    if (qApp) qApp->installEventFilter(this);
}

bool UiTheme::eventFilter(QObject *watched, QEvent *event) {
    if (event->type() == QEvent::Polish) {
        if (auto *combo = qobject_cast<QComboBox *>(watched)) styleComboView(combo);
        auto *widget = qobject_cast<QWidget *>(watched);
        if (widget && (widget->windowType() == Qt::Popup || widget->windowType() == Qt::ToolTip)) {
            widget->setWindowFlags(widget->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
            widget->setAttribute(Qt::WA_TranslucentBackground);
            if (qobject_cast<QAbstractItemView *>(widget)) {
                widget->setAttribute(Qt::WA_NoSystemBackground, false);
                widget->setAttribute(Qt::WA_StyledBackground);
            }
        }
    }
    return QObject::eventFilter(watched, event);
}

UiTheme &UiTheme::instance() {
    static UiTheme theme;
    return theme;
}

void UiTheme::restore() { apply(QSettings().value("ui/dark", false).toBool()); }

void UiTheme::setDark(bool dark) {
    QSettings().setValue("ui/dark", dark);
    if (dark != darkMode) apply(dark);
}

void UiTheme::apply(bool dark) {
    darkMode = dark;
    colors = dark ? darkPalette() : lightPalette();
    const ThemePalette &c = colors;
    QHash<QString, QString> tokens;
    auto add = [&](const QString &name, const QColor &color) { tokens.insert(name, color.name().toUpper()); };
    add("bgCanvas", c.bgCanvas);
    add("bgPanel", c.bgPanel);
    add("bgTrack", c.bgTrack);
    add("bgInput", c.bgInput);
    add("borderSubtle", c.borderSubtle);
    add("borderStrong", c.borderStrong);
    add("borderFocus", c.borderFocus);
    add("textPrimary", c.textPrimary);
    add("textMuted", c.textMuted);
    add("accent", c.accent);
    add("accentHover", c.accentHover);
    add("accentPressed", c.accentPressed);
    add("accentSoft", c.accentSoft);
    add("accentButtonText", c.accentButtonText);
    add("startMarker", c.startMarker);
    add("endMarker", c.endMarker);
    add("danger", c.danger);
    add("dangerSoft", c.dangerSoft);
    add("bgHover", c.bgHover);
    add("bgSelected", c.bgSelected);

    QFile file(":/resources/theme.qss");
    QString style;
    if (file.open(QIODevice::ReadOnly)) {
        style = QString::fromUtf8(file.readAll());
        for (auto it = tokens.cbegin(); it != tokens.cend(); ++it)
            style.replace("{{" + it.key() + "}}", it.value());
    }
    const QString suffix = dark ? "dark" : "light";
    style.replace("{{chevronImage}}", styleIcon("chevron-" + suffix, Ui::LineIcon::Chevron, c.textMuted));
    style.replace("{{checkImage}}", styleIcon("check-" + suffix, Ui::LineIcon::Check, c.accentButtonText));
    QApplication::setPalette(applicationPalette(c));
    qApp->setStyleSheet(style);
    for (auto *widget : QApplication::allWidgets()) {
        if (auto *combo = qobject_cast<QComboBox *>(widget)) styleComboView(combo);
    }
    for (auto *widget : QApplication::topLevelWidgets()) {
        widget->style()->unpolish(widget);
        widget->style()->polish(widget);
        widget->update();
    }
    emit changed();
}
