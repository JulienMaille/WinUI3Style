// SPDX-License-Identifier: LGPL-2.1-or-later
#include <winui3style/winui3backdrop.h>
#include <winui3style/winui3icons.h>
#include <winui3style/winui3style.h>

#include "winui3backdrop_p.h"
#include "winui3tokens_p.h"

#include <QApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QImage>
#include <QListView>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QStandardItemModel>
#include <QStyleFactory>
#include <QStyleOptionButton>
#include <QTabBar>
#include <QTableView>
#include <QToolBar>
#include <QTreeView>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace {

constexpr int DefaultRows = 10000;
constexpr int DefaultIterations = 80;
constexpr int Warmups = 5;

struct Options
{
    int rows = DefaultRows;
    int iterations = DefaultIterations;
    bool icons = true;
    QString style = QStringLiteral("winui3");
    // Empty or "none" leaves the window opaque (the default benchmark
    // behaviour); "mica"/"mica-alt"/"acrylic" request that backdrop on
    // every shown top-level scene window.
    QString backdrop;
};

double percentile(std::vector<double> values, double fraction)
{
    if (values.empty())
        return 0.0;
    std::sort(values.begin(), values.end());
    const int index =
            qBound(0, int(std::ceil(fraction * values.size())) - 1, int(values.size()) - 1);
    return values[index];
}

void benchmarkTokens()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(243, 243, 243));
    palette.setColor(QPalette::Highlight, QColor(0, 95, 184));
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    palette.setColor(QPalette::Accent, QColor(0, 120, 212));
#endif
    constexpr int iterations = 250000;
    const auto run = [&](const char *name, const auto &factory) {
        quint64 checksum = 0;
        QElapsedTimer timer;
        timer.start();
        for (int iteration = 0; iteration < iterations; ++iteration) {
            const WinUI3::Private::Tokens tokens = factory(palette);
            checksum += tokens.accentFill.rgba();
        }
        const qreal nanoseconds = qreal(timer.nsecsElapsed()) / iterations;
        qInfo().noquote() << QStringLiteral("%1 ns/call=%2 checksum=%3")
                                     .arg(QString::fromLatin1(name))
                                     .arg(nanoseconds, 0, 'f', 1)
                                     .arg(checksum);
    };
    run("tokens-uncached", WinUI3::Private::buildTokens);
    run("tokens-cached", WinUI3::Private::tokens);
}

void benchmarkButtonPaint(int iterations)
{
    QPushButton button(QStringLiteral("Accent"));
    button.setProperty(WinUI3::Style::ControlRoleProperty, QStringLiteral("accent"));
    button.resize(120, 32);
    QStyleOptionButton option;
    option.initFrom(&button);
    option.rect = button.rect();
    QImage image(button.size(), QImage::Format_ARGB32_Premultiplied);
    constexpr int paintsPerSample = 500;
    std::vector<double> samples;
    samples.reserve(iterations);
    for (int sample = -Warmups; sample < iterations; ++sample) {
        image.fill(Qt::transparent);
        QPainter painter(&image);
        QElapsedTimer timer;
        timer.start();
        for (int paint = 0; paint < paintsPerSample; ++paint)
            button.style()->drawPrimitive(QStyle::PE_PanelButtonCommand, &option, &painter,
                                          &button);
        const double nanoseconds = double(timer.nsecsElapsed()) / paintsPerSample;
        if (sample >= 0)
            samples.push_back(nanoseconds);
    }
    qInfo().noquote() << QStringLiteral("button-accent-paint p50=%1 ns p95=%2 ns samples=%3")
                                 .arg(percentile(samples, 0.50), 0, 'f', 1)
                                 .arg(percentile(samples, 0.95), 0, 'f', 1)
                                 .arg(samples.size());
}

void render(QWidget *widget, QImage *sink)
{
    sink->fill(Qt::transparent);
    widget->render(sink);
}

void report(const QString &name, QWidget *widget, int iterations,
            const std::function<void(int)> &beforeFrame)
{
    QImage image(widget->size(), QImage::Format_ARGB32_Premultiplied);
    for (int warmup = 0; warmup < Warmups; ++warmup) {
        beforeFrame(warmup);
        QCoreApplication::processEvents();
        render(widget, &image);
    }

    std::vector<double> samples;
    samples.reserve(iterations);
    for (int iteration = 0; iteration < iterations; ++iteration) {
        beforeFrame(iteration + Warmups);
        QCoreApplication::processEvents();
        QElapsedTimer timer;
        timer.start();
        render(widget, &image);
        samples.push_back(timer.nsecsElapsed() / 1000000.0);
    }

    qInfo().noquote() << QStringLiteral("%1 p50=%2 ms p95=%3 ms samples=%4")
                                 .arg(name)
                                 .arg(percentile(samples, 0.50), 0, 'f', 3)
                                 .arg(percentile(samples, 0.95), 0, 'f', 3)
                                 .arg(samples.size());
}

QIcon benchmarkIcon(int row)
{
    using WinUI3::Icon;
    constexpr Icon glyphs[] = { Icon::Folder, Icon::Settings, Icon::Search, Icon::Edit,
                                Icon::More };
    return WinUI3::icon(glyphs[row % (sizeof(glyphs) / sizeof(glyphs[0]))]);
}

WinUI3::Backdrop backdropFromName(const QString &name)
{
    if (name == QLatin1String("mica"))
        return WinUI3::Backdrop::Mica;
    if (name == QLatin1String("mica-alt") || name == QLatin1String("micaalt"))
        return WinUI3::Backdrop::MicaAlt;
    if (name == QLatin1String("acrylic"))
        return WinUI3::Backdrop::Acrylic;
    return WinUI3::Backdrop::None;
}

const char *effectiveBackdropName(WinUI3::Private::BackdropSurface surface)
{
    switch (surface) {
    case WinUI3::Private::BackdropSurface::Composited:
        return "composited";
    case WinUI3::Private::BackdropSurface::Painted:
        return "painted";
    case WinUI3::Private::BackdropSurface::Solid:
        return "solid";
    }
    return "solid";
}

void prepare(QWidget *widget, const QSize &size, const Options &options)
{
    const bool backdropRequested = widget->isWindow() && options.style != QLatin1String("fusion")
            && !options.backdrop.isEmpty() && options.backdrop != QLatin1String("none");
    if (backdropRequested)
        widget->setProperty(WinUI3::Style::BackdropProperty, options.backdrop);
    widget->resize(size);
    widget->show();
    QCoreApplication::processEvents();
    if (backdropRequested
        && WinUI3::Private::backdropEffectiveSurface(widget)
                == WinUI3::Private::BackdropSurface::Solid) {
        // Polish queues applyBackdrop via singleShot(0); if that has not
        // landed yet, apply synchronously (idempotent) so the warmup
        // frames in report() already paint in the requested mode.
        WinUI3::applyBackdrop(widget, backdropFromName(options.backdrop));
        QCoreApplication::processEvents();
    }
    if (backdropRequested)
        qInfo().noquote() << QStringLiteral("backdrop-effective=%1")
                                     .arg(QString::fromLatin1(effectiveBackdropName(
                                             WinUI3::Private::backdropEffectiveSurface(widget))));
}

void benchmarkList(const Options &options)
{
    QStandardItemModel model;
    for (int row = 0; row < options.rows; ++row) {
        auto *item = new QStandardItem(QStringLiteral("List item %1").arg(row));
        if (options.icons)
            item->setIcon(benchmarkIcon(row));
        model.appendRow(item);
    }

    QListView view;
    view.setModel(&model);
    view.setUniformItemSizes(true);
    prepare(&view, QSize(720, 540), options);
    report(options.icons ? QStringLiteral("list-icons") : QStringLiteral("list-no-icons"), &view,
           options.iterations, [&view](int frame) {
               view.verticalScrollBar()->setValue((frame * 37)
                                                  % qMax(1, view.verticalScrollBar()->maximum()));
           });
}

void benchmarkTree(const Options &options)
{
    QStandardItemModel model;
    model.setHorizontalHeaderLabels({ QStringLiteral("Tree") });
    const int parentCount = qMax(1, options.rows / 100);
    for (int parentRow = 0; parentRow < parentCount; ++parentRow) {
        auto *parent = new QStandardItem(QStringLiteral("Group %1").arg(parentRow));
        if (options.icons)
            parent->setIcon(benchmarkIcon(parentRow));
        const int children = qMin(100, options.rows - parentRow * 100);
        for (int childRow = 0; childRow < children; ++childRow) {
            auto *child = new QStandardItem(
                    QStringLiteral("Tree item %1.%2").arg(parentRow).arg(childRow));
            if (options.icons)
                child->setIcon(benchmarkIcon(parentRow + childRow));
            parent->appendRow(child);
        }
        model.appendRow(parent);
    }

    QTreeView view;
    view.setModel(&model);
    view.setUniformRowHeights(true);
    view.expandAll();
    prepare(&view, QSize(720, 540), options);
    report(options.icons ? QStringLiteral("tree-icons") : QStringLiteral("tree-no-icons"), &view,
           options.iterations, [&view](int frame) {
               view.verticalScrollBar()->setValue((frame * 29)
                                                  % qMax(1, view.verticalScrollBar()->maximum()));
           });
}

void benchmarkTable(const Options &options)
{
    constexpr int Columns = 6;
    QStandardItemModel model(options.rows, Columns);
    for (int row = 0; row < options.rows; ++row) {
        for (int column = 0; column < Columns; ++column) {
            auto *item = new QStandardItem(QStringLiteral("Cell %1/%2").arg(row).arg(column));
            if (options.icons && column == 0)
                item->setIcon(benchmarkIcon(row));
            model.setItem(row, column, item);
        }
    }
    model.setHorizontalHeaderLabels({ QStringLiteral("Name"), QStringLiteral("A"),
                                      QStringLiteral("B"), QStringLiteral("C"), QStringLiteral("D"),
                                      QStringLiteral("E") });

    QTableView view;
    view.setModel(&model);
    view.setAlternatingRowColors(false);
    view.horizontalHeader()->setStretchLastSection(true);
    prepare(&view, QSize(960, 540), options);
    report(options.icons ? QStringLiteral("table-icons") : QStringLiteral("table-no-icons"), &view,
           options.iterations, [&view](int frame) {
               view.verticalScrollBar()->setValue((frame * 23)
                                                  % qMax(1, view.verticalScrollBar()->maximum()));
           });
}

void benchmarkRichSurface(const Options &options)
{
    QWidget surface;
    auto *layout = new QVBoxLayout(&surface);
    auto *toolbar = new QToolBar(&surface);
    for (int action = 0; action < 96; ++action)
        toolbar->addAction(options.icons ? benchmarkIcon(action) : QIcon(),
                           QStringLiteral("Action %1").arg(action));
    layout->addWidget(toolbar);

    auto *tabs = new QTabBar(&surface);
    for (int tab = 0; tab < 32; ++tab)
        tabs->addTab(options.icons ? benchmarkIcon(tab) : QIcon(),
                     QStringLiteral("Tab %1").arg(tab));
    layout->addWidget(tabs);

    auto *model = new QStandardItemModel(500, 6, &surface);
    for (int row = 0; row < model->rowCount(); ++row)
        for (int column = 0; column < model->columnCount(); ++column)
            model->setData(model->index(row, column),
                           QStringLiteral("Rich %1/%2").arg(row).arg(column));
    auto *table = new QTableView(&surface);
    table->setModel(model);
    table->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table, 1);

    prepare(&surface, QSize(1100, 700), options);
    report(options.icons ? QStringLiteral("rich-surface-icons")
                         : QStringLiteral("rich-surface-no-icons"),
           &surface, options.iterations, [table](int frame) {
               table->verticalScrollBar()->setValue(
                       (frame * 17) % qMax(1, table->verticalScrollBar()->maximum()));
           });
}

void benchmarkDenseChrome(const Options &options)
{
    QWidget window;
    auto *layout = new QVBoxLayout(&window);
    auto *toolbar = new QToolBar(&window);
    for (int action = 0; action < 48; ++action)
        toolbar->addAction(options.icons ? benchmarkIcon(action) : QIcon(),
                           QStringLiteral("Action %1").arg(action));
    layout->addWidget(toolbar);

    auto *tabs = new QTabBar(&window);
    for (int tab = 0; tab < 16; ++tab)
        tabs->addTab(options.icons ? benchmarkIcon(tab) : QIcon(),
                     QStringLiteral("Tab %1").arg(tab));
    layout->addWidget(tabs);

    QWidget grid;
    auto *gridLayout = new QGridLayout(&grid);
    for (int row = 0; row < 6; ++row)
        for (int column = 0; column < 8; ++column)
            gridLayout->addWidget(
                    new QPushButton(QStringLiteral("Btn %1-%2").arg(row).arg(column), &grid), row,
                    column);
    layout->addWidget(&grid);

    prepare(&window, QSize(1100, 700), options);
    report(QStringLiteral("dense-chrome"), &window, options.iterations, [&grid](int frame) {
        Q_UNUSED(frame);
        grid.update();
    });
}

Options parseOptions(const QApplication &application)
{
    Options options;
    const QStringList arguments = application.arguments();
    for (int index = 1; index < arguments.size(); ++index) {
        const QString argument = arguments.at(index);
        if (argument == QStringLiteral("--no-icons")) {
            options.icons = false;
        } else if (argument.startsWith(QStringLiteral("--rows="))) {
            options.rows = qMax(1, argument.mid(7).toInt());
        } else if (argument.startsWith(QStringLiteral("--iterations="))) {
            options.iterations = qMax(1, argument.mid(13).toInt());
        } else if (argument.startsWith(QStringLiteral("--qstyle="))) {
            options.style = argument.mid(9);
        } else if (argument.startsWith(QStringLiteral("--backdrop="))) {
            options.backdrop = argument.mid(11).toLower();
        }
    }
    return options;
}

} // namespace

int main(int argc, char **argv)
{
    // Windows routes qInfo() to OutputDebugString when the process has no
    // console, which silently drops the report a piped reader needs. Force
    // every message onto stderr so tools/perf_compare.py sees it everywhere.
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &message) {
        fprintf(stderr, "%s\n", qPrintable(message));
    });
    QApplication application(argc, argv);
    const Options options = parseOptions(application);
    if (options.style == QLatin1String("fusion"))
        application.setStyle(QStyleFactory::create(QStringLiteral("fusion")));
    else
        application.setStyle(new WinUI3::Style(WinUI3::ThemeMode::Light));
    qInfo().noquote() << QStringLiteral("style=%1")
                                 .arg(QString::fromLatin1(
                                         application.style()->metaObject()->className()));
    qInfo().noquote() << QStringLiteral("platform=%1").arg(QGuiApplication::platformName());
    qInfo().noquote() << QStringLiteral("backdrop=%1")
                                 .arg(options.backdrop.isEmpty() ? QStringLiteral("none")
                                                                 : options.backdrop);

    benchmarkTokens();
    benchmarkButtonPaint(options.iterations);
    benchmarkList(options);
    benchmarkTree(options);
    benchmarkTable(options);
    benchmarkRichSurface(options);
    benchmarkDenseChrome(options);
    return 0;
}
