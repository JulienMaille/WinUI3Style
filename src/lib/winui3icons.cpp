// SPDX-License-Identifier: LGPL-2.1-or-later
#include <winui3style/winui3icons.h>

#include "winui3icons_p.h"
#include "winui3qtcompat_p.h"

#include <QFont>
#include <QFontDatabase>
#include <QCache>
#include <QGuiApplication>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPalette>
#include <QPointer>
#include <QThread>

#include <array>
#include <atomic>

namespace WinUI3 {

struct IconPixmapCacheKey
{
    int glyph = 0;
    quint64 variant = 0;
    int logicalWidth = 0;
    int logicalHeight = 0;
    int physicalWidth = 0;
    int physicalHeight = 0;
    qreal devicePixelRatio = 1.0;
    quint64 rgba64 = 0;
    int mode = 0;
    int state = 0;

    bool operator==(const IconPixmapCacheKey &other) const
    {
        return glyph == other.glyph && variant == other.variant
                && logicalWidth == other.logicalWidth && logicalHeight == other.logicalHeight
                && physicalWidth == other.physicalWidth && physicalHeight == other.physicalHeight
                && devicePixelRatio == other.devicePixelRatio && rgba64 == other.rgba64
                && mode == other.mode && state == other.state;
    }
};

struct ColoredIconCacheKey
{
    int glyph = 0;
    quint64 rgba64 = 0;

    bool operator==(const ColoredIconCacheKey &other) const
    {
        return glyph == other.glyph && rgba64 == other.rgba64;
    }
};

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
size_t qHash(const IconPixmapCacheKey &key, size_t seed = 0)
#else
uint qHash(const IconPixmapCacheKey &key, uint seed = 0)
#endif
{
    seed = ::qHash(key.glyph, seed);
    seed = ::qHash(key.variant, seed);
    seed = ::qHash(key.logicalWidth, seed);
    seed = ::qHash(key.logicalHeight, seed);
    seed = ::qHash(key.physicalWidth, seed);
    seed = ::qHash(key.physicalHeight, seed);
    seed = ::qHash(key.devicePixelRatio, seed);
    seed = ::qHash(key.rgba64, seed);
    seed = ::qHash(key.mode, seed);
    return ::qHash(key.state, seed);
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
size_t qHash(const ColoredIconCacheKey &key, size_t seed = 0)
#else
uint qHash(const ColoredIconCacheKey &key, uint seed = 0)
#endif
{
    return ::qHash(key.rgba64, ::qHash(key.glyph, seed));
}

namespace {

constexpr auto fluentIconNamePrefix = "winui3-fluent-icon:";
constexpr int fluentIconCount = static_cast<int>(Icon::Count);
constexpr int MaxPixmapCacheCost = 4096;
constexpr int MaxFontCacheCost = 64;
// Coloured QIcons are normally requested from paint paths. Keep this cache
// deliberately bounded because callers can provide arbitrary accent colors,
// while still avoiding a QIconEngine allocation for every paint event.
constexpr int MaxColoredIconCacheCost = 256;
std::atomic<int> forcedSegoeFontAvailability{ -1 };

QString codePointString(Icon icon, bool hasSegoeFont)
{
    if (hasSegoeFont) {
        char32_t ucs4 = 0;
        switch (icon) {
        case Icon::Add:
            ucs4 = 0xE710;
            break;
        case Icon::Remove:
            ucs4 = 0xE738; // Remove (Segoe Fluent Icons, PUA E700-E9F9)
            break;
        case Icon::Back:
            ucs4 = 0xE72B;
            break;
        case Icon::Check:
            ucs4 = 0xE73E;
            break;
        case Icon::ChevronDown:
            ucs4 = 0xE70D;
            break;
        case Icon::ChevronLeft:
            ucs4 = 0xE76B;
            break;
        case Icon::ChevronRight:
            ucs4 = 0xE76C;
            break;
        case Icon::ChevronUp:
            ucs4 = 0xE70E;
            break;
        case Icon::Clear:
            ucs4 = 0xE894;
            break;
        case Icon::Close:
            ucs4 = 0xE711;
            break;
        case Icon::Delete:
            ucs4 = 0xE74D;
            break;
        case Icon::Edit:
            ucs4 = 0xE70F;
            break;
        case Icon::Error:
            ucs4 = 0xE783;
            break;
        case Icon::Folder:
            ucs4 = 0xE8B7;
            break;
        case Icon::Help:
            ucs4 = 0xE897;
            break;
        case Icon::Home:
            ucs4 = 0xE80F;
            break;
        case Icon::Info:
            ucs4 = 0xE946;
            break;
        case Icon::More:
            ucs4 = 0xE712;
            break;
        case Icon::Pause:
            ucs4 = 0xE769;
            break;
        case Icon::Play:
            ucs4 = 0xE768;
            break;
        case Icon::Refresh:
            ucs4 = 0xE72C;
            break;
        case Icon::Save:
            ucs4 = 0xE74E;
            break;
        case Icon::Search:
            ucs4 = 0xE721;
            break;
        case Icon::Settings:
            ucs4 = 0xE713;
            break;
        case Icon::Stop:
            ucs4 = 0xE71A;
            break;
        case Icon::Document:
            ucs4 = 0xE7C3;
            break;
        case Icon::List:
            ucs4 = 0xE8FD;
            break;
        case Icon::Warning:
            ucs4 = 0xE7BA;
            break;
        case Icon::Restore:
            // ChromeRestore: two overlapping windows, the shape Qt asks for when
            // it floats a dock widget or restores a sub-window.
            ucs4 = 0xE923;
            break;
        case Icon::SortAscending:
            ucs4 = 0xE74A;
            break;
        case Icon::SortDescending:
            ucs4 = 0xE74B;
            break;
        case Icon::Accept:
            ucs4 = 0xE8FB;
            break;
        case Icon::ReturnKey:
            ucs4 = 0xE751;
            break;
        case Icon::Forward:
            ucs4 = 0xE72A;
            break;
        case Icon::FolderOpen:
            ucs4 = 0xE838;
            break;
        case Icon::Volume:
            ucs4 = 0xE767;
            break;
        case Icon::Mute:
            ucs4 = 0xE74F;
            break;
        case Icon::Previous:
            ucs4 = 0xE892;
            break;
        case Icon::Next:
            ucs4 = 0xE893;
            break;
        case Icon::Rewind:
            ucs4 = 0xEB9E;
            break;
        case Icon::FastForward:
            ucs4 = 0xEB9D;
            break;
        case Icon::Minimize:
            ucs4 = 0xE921;
            break;
        case Icon::Maximize:
            ucs4 = 0xE922;
            break;
        case Icon::Shield:
            ucs4 = 0xEA18;
            break;
        case Icon::Monitor:
            ucs4 = 0xE7FB;
            break;
        case Icon::StorageOptical:
            ucs4 = 0xE958;
            break;
        case Icon::HardDrive:
            ucs4 = 0xEDA2;
            break;
        case Icon::ChromeClose:
            ucs4 = 0xE8BB;
            break;
        case Icon::ButtonMenu:
            ucs4 = 0xEDE3;
            break;
        case Icon::ErrorBadge:
            ucs4 = 0xEA39;
            break;
        case Icon::NewFolder:
            ucs4 = 0xE8F4;
            break;
        case Icon::GetHelpApp:
            ucs4 = 0xEA6B;
            break;
        case Icon::MapDrive:
            ucs4 = 0xE8CE;
            break;
        case Icon::CaretSolidUp:
            ucs4 = 0xF090;
            break;
        case Icon::CaretSolidDown:
            ucs4 = 0xF08E;
            break;
        case Icon::ScrollBarArrowUp:
            ucs4 = 0xEDDB;
            break;
        case Icon::ScrollBarArrowDown:
            ucs4 = 0xEDDC;
            break;
        case Icon::GridView:
            ucs4 = 0xF0E2;
            break;
        case Icon::TVMonitor:
            ucs4 = 0xE7F4;
            break;
        case Icon::Unknown:
            ucs4 = 0xE9CE;
            break;
        case Icon::OpenFile:
            ucs4 = 0xE8E5;
            break;
        case Icon::Color:
            ucs4 = 0xE790;
            break;
        case Icon::EmojiTabSymbols:
            ucs4 = 0xED58;
            break;
        case Icon::Count:
            break; // sentinel, never rendered
        }
        return QString::fromUcs4(&ucs4, 1);
    }

    // System font standard Unicode fallback glyphs (BMP and non-BMP UCS4)
    char32_t ucs4 = 0;
    switch (icon) {
    case Icon::Add:
        ucs4 = 0x002B;
        break; // +
    case Icon::Remove:
        ucs4 = 0x2212;
        break; // − (Unicode minus sign)
    case Icon::Back:
        ucs4 = 0x2190;
        break; // ←
    case Icon::Check:
        ucs4 = 0x2713;
        break; // ✓
    case Icon::ChevronDown:
        ucs4 = 0x25BC;
        break; // ▼
    case Icon::ChevronLeft:
        ucs4 = 0x25C0;
        break; // ◀
    case Icon::ChevronRight:
        ucs4 = 0x25B6;
        break; // ▶
    case Icon::ChevronUp:
        ucs4 = 0x25B2;
        break; // ▲
    case Icon::Clear:
        ucs4 = 0x2715;
        break; // ✕
    case Icon::Close:
        ucs4 = 0x2715;
        break; // ✕
    case Icon::Delete:
        ucs4 = 0x1F5D1;
        break; // 🗑
    case Icon::Edit:
        ucs4 = 0x270F;
        break; // ✏
    case Icon::Error:
        ucs4 = 0x2716;
        break; // ✖
    case Icon::Folder:
        ucs4 = 0x1F4C1;
        break; // 📁
    case Icon::Help:
        ucs4 = 0x003F;
        break; // ?
    case Icon::Home:
        ucs4 = 0x2302;
        break; // 🏠 / ⌂
    case Icon::Info:
        ucs4 = 0x2139;
        break; // ℹ
    case Icon::More:
        ucs4 = 0x22EE;
        break; // ⋮
    case Icon::Pause:
        ucs4 = 0x23F8;
        break; // ⏸
    case Icon::Play:
        ucs4 = 0x25B6;
        break; // ▶
    case Icon::Refresh:
        ucs4 = 0x21BB;
        break; // ↻
    case Icon::Save:
        ucs4 = 0x1F4BE;
        break; // 💾
    case Icon::Search:
        ucs4 = 0x1F50D;
        break; // 🔍
    case Icon::Settings:
        ucs4 = 0x2699;
        break; // ⚙
    case Icon::Stop:
        ucs4 = 0x23F9;
        break; // ⏹
    case Icon::Document:
        ucs4 = 0x1F4C4;
        break; // 📄
    case Icon::List:
        ucs4 = 0x2630;
        break; // ☰
    case Icon::Warning:
        ucs4 = 0x26A0;
        break; // ⚠️
    case Icon::Restore:
        ucs4 = 0x29C9;
        break; // ⧉ two joined squares
    case Icon::SortAscending:
        ucs4 = 0x2191;
        break; // ↑
    case Icon::SortDescending:
        ucs4 = 0x2193;
        break; // ↓
    case Icon::Accept:
        ucs4 = 0x2713;
        break; // ✓
    case Icon::ReturnKey:
        ucs4 = 0x21B5;
        break; // ↵
    case Icon::Forward:
        ucs4 = 0x2192;
        break; // →
    case Icon::FolderOpen:
        ucs4 = 0x1F4C2;
        break; // 📂
    case Icon::Volume:
        ucs4 = 0x1F50A;
        break; // 🔊
    case Icon::Mute:
        ucs4 = 0x1F507;
        break; // 🔇
    case Icon::Previous:
        ucs4 = 0x23EE;
        break; // ⏮
    case Icon::Next:
        ucs4 = 0x23ED;
        break; // ⏭
    case Icon::Rewind:
        ucs4 = 0x23EA;
        break; // ⏪
    case Icon::FastForward:
        ucs4 = 0x23E9;
        break; // ⏩
    case Icon::Minimize:
        ucs4 = 0x2212;
        break; // −
    case Icon::Maximize:
        ucs4 = 0x25A1;
        break; // □
    case Icon::Shield:
        ucs4 = 0x1F6E1;
        break; // 🛡
    case Icon::Monitor:
        ucs4 = 0x1F5A5;
        break; // 🖥
    case Icon::StorageOptical:
        ucs4 = 0x1F4BF;
        break; // 💿
    case Icon::HardDrive:
        ucs4 = 0x1F4BD;
        break; // 💽
    case Icon::ChromeClose:
        ucs4 = 0x2715;
        break; // ✕
    case Icon::ButtonMenu:
        ucs4 = 0x2630;
        break; // ☰
    case Icon::ErrorBadge:
        ucs4 = 0x26D4;
        break; // ⛔
    case Icon::NewFolder:
        ucs4 = 0x1F4C1;
        break; // 📁
    case Icon::GetHelpApp:
        ucs4 = 0x2753;
        break; // ❓
    case Icon::CaretSolidUp:
        ucs4 = 0x25B2;
        break; // ▲ solid up caret (same shape as ChevronUp's fallback)
    case Icon::CaretSolidDown:
        ucs4 = 0x25BC;
        break; // ▼ solid down caret (same shape as ChevronDown's fallback)
    case Icon::ScrollBarArrowUp:
        ucs4 = 0x25B2;
        break; // ▲ fallback for hosts without Segoe Fluent Icons
    case Icon::ScrollBarArrowDown:
        ucs4 = 0x25BC;
        break; // ▼ fallback for hosts without Segoe Fluent Icons
    case Icon::GridView:
        ucs4 = 0x25A6;
        break; // ▦ grid-square fallback for hosts without the icon font
    case Icon::MapDrive:
    case Icon::TVMonitor:
    case Icon::Unknown:
        return {}; // painted by the vector fallback
    case Icon::OpenFile:
        ucs4 = 0x1F4C4;
        break; // 📄 page marker; no dedicated open-file Unicode glyph
    case Icon::Color:
        ucs4 = 0x1F3A8;
        break; // 🎨 artist palette
    case Icon::EmojiTabSymbols:
        ucs4 = 0x1F4A1;
        break; // 💡 symbol mark fallback
    case Icon::Count:
        break; // sentinel, never rendered
    }
    return QString::fromUcs4(&ucs4, 1);
}

bool hasVectorFallback(Icon icon)
{
    switch (icon) {
    case Icon::Add:
    case Icon::Remove:
    case Icon::Back:
    case Icon::Check:
    case Icon::ChevronDown:
    case Icon::ChevronLeft:
    case Icon::ChevronRight:
    case Icon::ChevronUp:
    case Icon::Clear:
    case Icon::Close:
    case Icon::MapDrive:
    case Icon::TVMonitor:
    case Icon::Unknown:
    case Icon::Restore:
    case Icon::Save:
    case Icon::SortAscending:
    case Icon::SortDescending:
        return true;
    default:
        return false;
    }
}

QPainterPath vectorFallbackPath(Icon icon)
{
    QPainterPath path;
    switch (icon) {
    case Icon::Add:
        path.moveTo(12, 5);
        path.lineTo(12, 19);
        path.moveTo(5, 12);
        path.lineTo(19, 12);
        break;
    case Icon::Remove:
        path.moveTo(5, 12);
        path.lineTo(19, 12);
        break;
    case Icon::Back:
        path.moveTo(4, 12);
        path.lineTo(20, 12);
        path.moveTo(4, 12);
        path.lineTo(10, 6);
        path.moveTo(4, 12);
        path.lineTo(10, 18);
        break;
    case Icon::Check:
        path.moveTo(4, 12);
        path.lineTo(10, 18);
        path.lineTo(20, 6);
        break;
    case Icon::ChevronDown:
        path.moveTo(5, 9);
        path.lineTo(12, 16);
        path.lineTo(19, 9);
        break;
    case Icon::ChevronLeft:
        path.moveTo(15, 5);
        path.lineTo(8, 12);
        path.lineTo(15, 19);
        break;
    case Icon::ChevronRight:
        path.moveTo(9, 5);
        path.lineTo(16, 12);
        path.lineTo(9, 19);
        break;
    case Icon::ChevronUp:
        path.moveTo(5, 15);
        path.lineTo(12, 8);
        path.lineTo(19, 15);
        break;
    case Icon::Clear:
    case Icon::Close:
        path.moveTo(6, 6);
        path.lineTo(18, 18);
        path.moveTo(18, 6);
        path.lineTo(6, 18);
        break;
    case Icon::Restore:
        // Two overlapping windows in the 24 px design box, drawn as outlines so
        // the fallback keeps the same 1.8 px stroke as the other marks instead
        // of the filled faces the base Windows style uses.
        path.addRect(QRectF(8.0, 3.5, 12.5, 12.5));
        path.addRect(QRectF(3.5, 8.0, 12.5, 12.5));
        break;
    case Icon::Save:
        // E74E floppy: chamfered top-right corner, shutter hanging from the
        // top edge, label rising from the bottom edge. The U+1F4BE emoji
        // fallback rasterizes as a filled silhouette, which the button
        // recolor pass turns into a solid blob (issue #54).
        path.moveTo(16, 3);
        path.lineTo(3, 3);
        path.lineTo(3, 21);
        path.lineTo(21, 21);
        path.lineTo(21, 8);
        path.closeSubpath();
        path.moveTo(7, 3);
        path.lineTo(7, 8.5);
        path.lineTo(15.5, 8.5);
        path.lineTo(15.5, 3);
        path.moveTo(5.5, 21);
        path.lineTo(5.5, 13);
        path.lineTo(18.5, 13);
        path.lineTo(18.5, 21);
        break;
    case Icon::MapDrive:
        path.addRoundedRect(QRectF(3, 4, 18, 9), 1.5, 1.5);
        path.moveTo(16, 9);
        path.lineTo(18, 9);
        path.moveTo(12, 13);
        path.lineTo(12, 18);
        path.moveTo(5, 18);
        path.lineTo(19, 18);
        path.moveTo(5, 18);
        path.lineTo(5, 21);
        path.moveTo(19, 18);
        path.lineTo(19, 21);
        break;
    case Icon::TVMonitor:
        path.addRoundedRect(QRectF(3, 4, 18, 13), 1.5, 1.5);
        path.moveTo(8, 17);
        path.lineTo(6, 21);
        path.moveTo(16, 17);
        path.lineTo(18, 21);
        break;
    case Icon::Unknown:
        path.addEllipse(QRectF(3, 3, 18, 18));
        path.moveTo(9, 9);
        path.cubicTo(9, 6.5, 15, 6.5, 15, 9.5);
        path.cubicTo(15, 12, 12, 11.5, 12, 14);
        path.moveTo(12, 17);
        path.lineTo(12, 17.15);
        break;
    case Icon::SortAscending:
    case Icon::SortDescending: {
        // Pinned DataGrid sort glyph: one full-height stem with a V head at
        // the ordered end (E74A points up, E74B points down).
        const bool ascending = icon == Icon::SortAscending;
        const qreal head = ascending ? 3.0 : 21.0;
        const qreal bar = ascending ? 10.0 : 14.0;
        path.moveTo(12.0, ascending ? 21.0 : 3.0);
        path.lineTo(12.0, head);
        path.moveTo(12.0, head);
        path.lineTo(5.0, bar);
        path.moveTo(12.0, head);
        path.lineTo(19.0, bar);
        break;
    }
    default:
        break;
    }
    return path;
}

void paintVectorFallback(QPainter *painter, const QRect &rect, Icon icon, const QColor &color)
{
    if (!hasVectorFallback(icon) || rect.isEmpty())
        return;
    const qreal side = qMin(rect.width(), rect.height());
    const qreal scale = side / 24.0;
    const QPointF origin(rect.x() + (rect.width() - side) / 2.0,
                         rect.y() + (rect.height() - side) / 2.0);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(
            QPen(color, qMax<qreal>(1.0, 1.8 * scale), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->setBrush(Qt::NoBrush);
    painter->translate(origin);
    painter->scale(scale, scale);
    painter->drawPath(vectorFallbackPath(icon));
    painter->restore();
}

struct ParsedFluentIcon
{
    Icon glyph = Icon::Add;
};

bool parseFluentIconName(const QString &name, ParsedFluentIcon *parsed)
{
    const QString prefix = QString::fromLatin1(fluentIconNamePrefix);
    if (!name.startsWith(prefix))
        return false;

    const int variantSeparator = name.indexOf(QLatin1Char(':'), prefix.size());
    const int numberLength =
            variantSeparator >= 0 ? variantSeparator - prefix.size() : name.size() - prefix.size();
    bool ok = false;
    const int value = name.mid(prefix.size(), numberLength).toInt(&ok);
    if (!ok || value < 0 || value >= fluentIconCount)
        return false;

    if (parsed) {
        parsed->glyph = static_cast<Icon>(value);
    }
    return true;
}

class IconRuntime final
{
public:
    IconRuntime()
    {
        m_pixmaps.setMaxCost(MaxPixmapCacheCost);
        m_fonts.setMaxCost(MaxFontCacheCost);
        m_coloredIcons.setMaxCost(MaxColoredIconCacheCost);
    }

    void syncApplication()
    {
        auto *application = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
        if (application == m_application)
            return;

        if (m_fontDatabaseConnection)
            QObject::disconnect(m_fontDatabaseConnection);
        m_application = application;
        m_fontDatabaseConnection = {};
        invalidate();
        if (application) {
            m_fontDatabaseConnection =
                    QObject::connect(application, &QGuiApplication::fontDatabaseChanged,
                                     application, [this] { invalidate(); });
        }
    }

    // GUI-thread-only: the QPointer, QString and QCache members below are
    // mutated here (and cleared by invalidate()). Callers must only reach
    // this runtime where canUseGuiCache() is true; worker-thread paint uses
    // offThreadFluentFont() and never touches the runtime.
    QString fluentFontFamily()
    {
        syncApplication();
        if (!m_fontFamilyResolved) {
            const QString fluent = QStringLiteral("Segoe Fluent Icons");
            const QString mdl2 = QStringLiteral("Segoe MDL2 Assets");
            const QStringList families = Private::fontFamilies();
            const bool hasSegoe = Private::segoeIconFontAvailable();
            if (hasSegoe && families.contains(fluent)) {
                m_fontFamily = fluent;
                m_hasSegoeFont = true;
            } else if (hasSegoe && families.contains(mdl2)) {
                m_fontFamily = mdl2;
                m_hasSegoeFont = true;
            } else {
                m_fontFamily.clear(); // Empty string defaults to application default/system font
                m_hasSegoeFont = false;
            }
            m_fontFamilyResolved = true;
        }
        return m_fontFamily;
    }

    bool hasSegoeFont()
    {
        syncApplication();
        if (!m_fontFamilyResolved)
            fluentFontFamily();
        return m_hasSegoeFont;
    }

    QFont fluentFont(int pixelSize)
    {
        syncApplication();
        if (QFont *cached = m_fonts.object(pixelSize))
            return *cached;

        const QString family = fluentFontFamily();
        QFont font = family.isEmpty() ? QFont() : QFont(family);
        font.setPixelSize(pixelSize);
        m_fonts.insert(pixelSize, new QFont(font));
        return *m_fonts.object(pixelSize);
    }

    // Test-only seams (see winui3icons_p.h): the icons unit test drives
    // these to prove worker-thread isolation and value semantics. Production
    // code must not use them.
    bool fontFamilyResolvedForTest() const { return m_fontFamilyResolved; }
    void invalidateForTest() { invalidate(); }

    QPixmap *findPixmap(const IconPixmapCacheKey &key) { return m_pixmaps.object(key); }

    void insertPixmap(const IconPixmapCacheKey &key, const QPixmap &pixmap)
    {
        const qint64 bytes = qint64(pixmap.width()) * pixmap.height() * 4;
        if (bytes <= 0 || bytes > qint64(MaxPixmapCacheCost) * 1024)
            return;
        const int cost = qMax(1, int((bytes + 1023) / 1024));
        m_pixmaps.insert(key, new QPixmap(pixmap), cost);
    }

    QIcon *findColoredIcon(const ColoredIconCacheKey &key) { return m_coloredIcons.object(key); }

    void insertColoredIcon(const ColoredIconCacheKey &key, const QIcon &icon)
    {
        m_coloredIcons.insert(key, new QIcon(icon));
    }

private:
    void invalidate()
    {
        m_fontFamily.clear();
        m_fontFamilyResolved = false;
        m_fonts.clear();
        m_pixmaps.clear();
        m_coloredIcons.clear();
    }

    QPointer<QGuiApplication> m_application;
    QMetaObject::Connection m_fontDatabaseConnection;
    QString m_fontFamily;
    bool m_fontFamilyResolved = false;
    bool m_hasSegoeFont = false;
    QCache<int, QFont> m_fonts;
    QCache<IconPixmapCacheKey, QPixmap> m_pixmaps;
    QCache<ColoredIconCacheKey, QIcon> m_coloredIcons;
};

IconRuntime &iconRuntime()
{
    static IconRuntime runtime;
    return runtime;
}

QString glyphString(Icon glyph, bool hasSegoeFont)
{
    const int index = static_cast<int>(glyph);
    if (index < 0 || index >= fluentIconCount)
        return {};

    if (hasSegoeFont) {
        static const std::array<QString, fluentIconCount> segoeGlyphs = [] {
            std::array<QString, fluentIconCount> result;
            for (int i = 0; i < fluentIconCount; ++i)
                result[i] = codePointString(static_cast<Icon>(i), true);
            return result;
        }();
        return segoeGlyphs[index];
    }

    static const std::array<QString, fluentIconCount> fallbackGlyphs = [] {
        std::array<QString, fluentIconCount> result;
        for (int i = 0; i < fluentIconCount; ++i)
            result[i] = codePointString(static_cast<Icon>(i), false);
        return result;
    }();
    return fallbackGlyphs[index];
}

bool canUseGuiCache()
{
    const auto *application = qobject_cast<const QGuiApplication *>(QCoreApplication::instance());
    return application && QThread::currentThread() == application->thread();
}

class FluentIconEngine final : public QIconEngine
{
public:
    explicit FluentIconEngine(Icon icon, const QColor &color = {})
        : m_icon(icon),
          m_color(color),
          m_iconName(QString::fromLatin1(fluentIconNamePrefix)
                     + QString::number(static_cast<int>(icon)))
    {
    }

    QIconEngine *clone() const override { return new FluentIconEngine(m_icon, m_color); }

    QString key() const override { return QStringLiteral("WinUI3FluentIconEngine"); }

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    // Qt 6's QIconEngine::iconName() is not const (Qt 5's is).
    QString iconName() override { return m_iconName; }
#endif

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap result(size);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        paint(&painter, result.rect(), mode, state);
        return result;
    }

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        painter->save();
        painter->setRenderHint(QPainter::TextAntialiasing);

        const int pixelSize = qMax(8, qMin(rect.width(), rect.height()));
        bool hasSegoe = false;
        if (canUseGuiCache()) {
            painter->setFont(iconRuntime().fluentFont(pixelSize));
            hasSegoe = iconRuntime().hasSegoeFont();
        } else {
            const QString fluent = QStringLiteral("Segoe Fluent Icons");
            const QString mdl2 = QStringLiteral("Segoe MDL2 Assets");
            const QStringList families = Private::fontFamilies();
            hasSegoe = Private::segoeIconFontAvailable();
            QFont font = hasSegoe ? QFont(families.contains(fluent) ? fluent : mdl2) : QFont();
            font.setPixelSize(pixelSize);
            painter->setFont(font);
        }

        QColor color = m_color;
        if (!color.isValid()) {
            const QPalette palette = qApp ? qApp->palette() : QPalette();
            color = palette.color(mode == QIcon::Disabled ? QPalette::Disabled : QPalette::Active,
                                  QPalette::WindowText);
        }
        if (!hasSegoe && hasVectorFallback(m_icon)) {
            paintVectorFallback(painter, rect, m_icon, color);
        } else {
            painter->setPen(color);
            painter->drawText(rect, Qt::AlignCenter, glyphString(m_icon, hasSegoe));
        }
        painter->restore();
    }

    QSize actualSize(const QSize &size, QIcon::Mode, QIcon::State) override { return size; }

private:
    Icon m_icon;
    QColor m_color;
    QString m_iconName;
};

const QIcon &cachedIcon(Icon glyph)
{
    static const QIcon empty;
    static const std::array<QIcon, fluentIconCount> icons = [] {
        std::array<QIcon, fluentIconCount> result;
        for (int index = 0; index < fluentIconCount; ++index)
            result[index] = QIcon(new FluentIconEngine(static_cast<Icon>(index)));
        return result;
    }();
    const int index = static_cast<int>(glyph);
    return index >= 0 && index < fluentIconCount ? icons[index] : empty;
}

} // namespace

QIcon icon(Icon glyph)
{
    return cachedIcon(glyph);
}

namespace Private {

QFont fluentFontForTest(int pixelSize)
{
    // Fixed: by-value return (QFont is implicitly shared, cheap) so callers
    // never alias the QCache-owned slot that invalidate()/clear() or LRU
    // eviction can delete.
    return iconRuntime().fluentFont(pixelSize);
}

QFont offThreadFluentFontForTest(int pixelSize)
{
    // Fixed: mirrors the corrected worker-thread paint path — constructs
    // the font without touching the shared IconRuntime, so a worker-thread
    // resolution leaves iconFontCacheResolvedForTest() false.
    if (canUseGuiCache())
        return iconRuntime().fluentFont(pixelSize);
    const QString fluent = QStringLiteral("Segoe Fluent Icons");
    const QString mdl2 = QStringLiteral("Segoe MDL2 Assets");
    const QStringList families = Private::fontFamilies();
    const bool hasSegoe = Private::segoeIconFontAvailable();
    QFont font = hasSegoe ? QFont(families.contains(fluent) ? fluent : mdl2) : QFont();
    font.setPixelSize(pixelSize);
    return font;
}

bool iconFontCacheResolvedForTest()
{
    return iconRuntime().fontFamilyResolvedForTest();
}

bool segoeIconFontAvailable()
{
    const int forced = forcedSegoeFontAvailability.load(std::memory_order_relaxed);
    if (forced >= 0)
        return forced != 0;
    const QStringList families = Private::cachedFontFamilies();
    return families.contains(QStringLiteral("Segoe Fluent Icons"))
            || families.contains(QStringLiteral("Segoe MDL2 Assets"));
}

void setIconFontAvailabilityOverrideForTest(int available)
{
    forcedSegoeFontAvailability.store(available, std::memory_order_relaxed);
    invalidateIconCachesForTest();
}

void invalidateIconCachesForTest()
{
    iconRuntime().invalidateForTest();
}

} // namespace Private

QIcon icon(Icon glyph, const QColor &color)
{
    if (!color.isValid())
        return icon(glyph);

    // QStyle paint paths are GUI-thread-only. Keep the fallback for callers
    // that use this public helper before a GUI application exists or from a
    // worker thread; those calls retain the exact historical engine path.
    if (!canUseGuiCache())
        return QIcon(new FluentIconEngine(glyph, color));

    IconRuntime &runtime = iconRuntime();
    runtime.syncApplication();
    const ColoredIconCacheKey key{ static_cast<int>(glyph), quint64(color.rgba64()) };
    if (QIcon *cached = runtime.findColoredIcon(key))
        return *cached;

    // The cached value owns the same FluentIconEngine implementation that
    // the old per-call path created. Only the lifetime changes: rasterization
    // and QIconEngine::pixmap() behavior remain byte-for-byte identical.
    const QIcon colored(new FluentIconEngine(glyph, color));
    runtime.insertColoredIcon(key, colored);
    return colored;
}

bool isFluentIcon(const QIcon &icon)
{
    return parseFluentIconName(icon.name(), nullptr);
}

QPixmap iconPixmap(const QIcon &source, const QSize &size, qreal devicePixelRatio,
                   const QColor &foreground, QIcon::Mode mode, QIcon::State state)
{
    if (source.isNull() || size.isEmpty())
        return {};
    if (devicePixelRatio <= 0.0)
        devicePixelRatio = 1.0;
    ParsedFluentIcon parsed;
    if (!parseFluentIconName(source.name(), &parsed) || !foreground.isValid()) {
        return Private::iconPixmap(source, size, devicePixelRatio, mode, state);
    }

    const bool neutralSource = source.cacheKey() == cachedIcon(parsed.glyph).cacheKey();
    // Keep the public icon name stable. A coloured QIcon has a distinct
    // cache identity, so include that identity only in the private pixmap
    // key and render its source directly to preserve its alpha. The neutral
    // source also carries the application WindowText alpha; include the
    // application palette identity so a palette change cannot reuse it.
    quint64 variant = 0;
    if (!neutralSource) {
        variant = quint64(source.cacheKey());
    } else if (auto *application = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        variant = quint64(application->palette().cacheKey());
    }

    const QSize physicalSize(qMax(1, qRound(size.width() * devicePixelRatio)),
                             qMax(1, qRound(size.height() * devicePixelRatio)));
    const IconPixmapCacheKey key{ static_cast<int>(parsed.glyph),
                                  variant,
                                  size.width(),
                                  size.height(),
                                  physicalSize.width(),
                                  physicalSize.height(),
                                  devicePixelRatio,
                                  quint64(foreground.rgba64()),
                                  static_cast<int>(mode),
                                  static_cast<int>(state) };
    if (!canUseGuiCache())
        return Private::iconPixmap(source, size, devicePixelRatio, mode, state);

    IconRuntime &runtime = iconRuntime();
    runtime.syncApplication();
    if (QPixmap *cached = runtime.findPixmap(key))
        return *cached;

    // Keep the source alpha exactly as QIcon::pixmap() produces it. The
    // foreground and application-palette identities are part of the key, so
    // local-palette recolouring cannot reuse a stale mask.
    QPixmap pixmap = Private::iconPixmap(source, size, devicePixelRatio, mode, state);
    if (pixmap.isNull())
        return pixmap;

    QPainter painter(&pixmap);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(pixmap.rect(), foreground);
    painter.end();
    runtime.insertPixmap(key, pixmap);
    return pixmap;
}

} // namespace WinUI3
