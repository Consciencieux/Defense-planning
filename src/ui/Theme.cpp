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
    return {"#F6F7F9", "#FFFFFF", "#ECEEF2", "#FFFFFF", "#E3E5EA", "#C4C9D3", "#4B83F1",
            "#1C2028", "#626977", "#1661D5", "#0C53BA", "#0746A5", "#E5EFFF", "#FFFFFF",
            "#0575FF", "#E73E43", "#B9382C", "#FCECE9", "#F0F1F4", "#E7EFFC"};
}
ThemePalette darkPalette() {
    return {"#17181C", "#212227", "#2C2E34", "#282A30", "#34363F", "#51535D", "#85AEFF",
            "#F0F1F5", "#ADB2BE", "#86B6FF", "#99C3FF", "#B7D3FF", "#253C60", "#131E30",
            "#54AEFF", "#FF5F65", "#FF8888", "#482E34", "#2D3038", "#2E4060"};
}
QString styleIcon(const QString &name, Ui::LineIcon icon, const QColor &color) {
    const QString resource = ":/resources/icons/" + name + ".svg";
    if (!QIcon(resource).isNull()) return resource;
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/theme-icons";
    QDir().mkpath(directory);
    const QString path = directory + "/" + name + ".png";
    QPixmap image(64, 64);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    Ui::drawLineIcon(&painter, QRectF(0, 0, 64, 64), icon, color);
    painter.end();
    image.save(path);
    return QDir::fromNativeSeparators(path);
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
    if (event->type() == QEvent::Polish)
        if (auto *combo = qobject_cast<QComboBox *>(watched)) styleComboView(combo);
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
