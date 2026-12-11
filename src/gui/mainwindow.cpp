// SPDX-License-Identifier: MIT
#include "mainwindow.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QTextBrowser>
#include <QThread>
#include <QTime>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <cstdio>

#include "diagramview.hpp"
#include "i18n.hpp"

namespace gui {

namespace {

const char* kRepoUrl = "https://github.com/Siyavush3/dag2drawio";

QString qs(const std::string& s) { return QString::fromStdString(s); }
std::string ss(const QString& s) { return s.toStdString(); }

QString nativePath(const QString& p) { return QDir::toNativeSeparators(p); }

// Translates a message of the core library ("text" or "text: detail").
QString coreMessage(const std::string& msg) {
    QString m = QString::fromStdString(msg);
    QString whole = L(msg.c_str());
    if (whole != m) return whole;
    int colon = m.indexOf(": ");
    if (colon > 0) {
        QString head = m.left(colon);
        QString tr = L(head.toUtf8().constData());
        if (tr != head) return tr + m.mid(colon);
    }
    return m;
}

}  // namespace

RunResult runAnalysis(const d2d::Options& opt) {
    RunResult r;
    QElapsedTimer timer;
    timer.start();
    r.leftToRight = opt.leftToRight;
    auto log = [&r](const std::string& line) { r.log.push_back(line); };
    std::vector<d2d::SourceFile> files;
    if (!d2d::collectFiles(opt, files, r.error, log)) return r;
    r.log.push_back("files: " + std::to_string(files.size()));
    r.pages = d2d::buildGraphs(files, opt, r.stats);
    for (auto& w : r.stats.warnings) r.log.push_back("warning: " + w);
    if (r.pages.empty()) {
        if (opt.mode == d2d::Mode::Sql) r.error = "nothing to draw: no SQL that reads or writes tables was found";
        else if (opt.mode == d2d::Mode::Dag) r.error = "nothing to draw: no DAGs were found";
        else r.error = "nothing to draw: no DAGs and no SQL data flow found";
        return r;
    }
    std::string text = d2d::renderOutput(r.pages, opt);
    r.stats.outputPath = opt.output;
    if (!d2d::writeOutputFile(opt.output, text, r.error)) return r;
    r.ok = true;
    r.seconds = timer.elapsed() / 1000.0;
    return r;
}

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------
MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setAcceptDrops(true);
    buildUi();
    buildMenus();
    loadSettings();
    retranslate();
    updateModeUi(false);
    updatePlaceholder();
}

MainWindow::~MainWindow() {
    if (worker_) {
        worker_->wait();
    }
}

void MainWindow::buildUi() {
    // ----- Left panel: settings -----
    auto* left = new QWidget;
    auto* lv = new QVBoxLayout(left);
    lv->setContentsMargins(10, 10, 10, 10);
    lv->setSpacing(10);

    srcBox_ = new QGroupBox;
    auto* sv = new QVBoxLayout(srcBox_);
    inputs_ = new QListWidget;
    inputs_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    inputs_->setMinimumHeight(90);
    inputs_->setMaximumHeight(140);
    inputs_->setTextElideMode(Qt::ElideMiddle);
    inputs_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    inputs_->setWordWrap(false);
    dropHint_ = new QLabel(inputs_->viewport());
    dropHint_->setAlignment(Qt::AlignCenter);
    dropHint_->setWordWrap(true);
    dropHint_->setStyleSheet("color: #8a8f98;");
    dropHint_->setAttribute(Qt::WA_TransparentForMouseEvents);
    sv->addWidget(inputs_);
    auto* sb = new QHBoxLayout;
    addFolderBtn_ = new QPushButton;
    addFileBtn_ = new QPushButton;
    removeBtn_ = new QToolButton;
    removeBtn_->setIcon(style()->standardIcon(QStyle::SP_DialogCancelButton));
    clearBtn_ = new QToolButton;
    clearBtn_->setIcon(style()->standardIcon(QStyle::SP_DialogResetButton));
    sb->addWidget(addFolderBtn_);
    sb->addWidget(addFileBtn_);
    sb->addStretch();
    sb->addWidget(removeBtn_);
    sb->addWidget(clearBtn_);
    sv->addLayout(sb);
    lv->addWidget(srcBox_);

    modeBox_ = new QGroupBox;
    auto* mv = new QVBoxLayout(modeBox_);
    modeGroup_ = new QButtonGroup(this);
    modeAll_ = new QRadioButton;
    modeSql_ = new QRadioButton;
    modeDag_ = new QRadioButton;
    modeGroup_->addButton(modeAll_, static_cast<int>(d2d::Mode::All));
    modeGroup_->addButton(modeSql_, static_cast<int>(d2d::Mode::Sql));
    modeGroup_->addButton(modeDag_, static_cast<int>(d2d::Mode::Dag));
    modeAll_->setChecked(true);
    mv->addWidget(modeAll_);
    mv->addWidget(modeSql_);
    mv->addWidget(modeDag_);
    modeHelp_ = new QLabel;
    modeHelp_->setWordWrap(true);
    modeHelp_->setStyleSheet("color: #5f6368; margin-left: 2px;");
    mv->addWidget(modeHelp_);
    taskSql_ = new QCheckBox;
    mv->addWidget(taskSql_);
    lv->addWidget(modeBox_);

    lookBox_ = new QGroupBox;
    auto* lf = new QFormLayout(lookBox_);
    lf->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    direction_ = new QComboBox;
    direction_->addItems({QString(), QString()});
    group_ = new QComboBox;
    group_->addItems({QString(), QString(), QString()});
    directionLabel_ = new QLabel;
    groupLabel_ = new QLabel;
    lf->addRow(directionLabel_, direction_);
    lf->addRow(groupLabel_, group_);
    split_ = new QCheckBox;
    flow_ = new QCheckBox;
    flow_->setChecked(true);
    mergeTech_ = new QCheckBox;
    mergeTech_->setChecked(true);
    legend_ = new QCheckBox;
    legend_->setChecked(true);
    edgeLabels_ = new QCheckBox;
    queries_ = new QCheckBox;
    queries_->setChecked(true);
    allPython_ = new QCheckBox;
    lf->addRow(flow_);
    lf->addRow(split_);
    lf->addRow(mergeTech_);
    lf->addRow(legend_);
    lf->addRow(edgeLabels_);
    lf->addRow(queries_);
    lf->addRow(allPython_);
    excludeLabel_ = new QLabel;
    excludes_ = new QLineEdit;
    excludes_->setClearButtonEnabled(true);
    lf->addRow(excludeLabel_, excludes_);
    lv->addWidget(lookBox_);

    outBox_ = new QGroupBox;
    auto* of = new QFormLayout(outBox_);
    of->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    format_ = new QComboBox;
    format_->addItems({"draw.io (.drawio)", "Mermaid (.mmd)", "JSON (.json)"});
    formatLabel_ = new QLabel;
    of->addRow(formatLabel_, format_);
    auto* orow = new QHBoxLayout;
    output_ = new QLineEdit;
    outputBtn_ = new QToolButton;
    outputBtn_->setText("...");
    orow->addWidget(output_);
    orow->addWidget(outputBtn_);
    of->addRow(orow);
    lv->addWidget(outBox_);

    runBtn_ = new QPushButton;
    runBtn_->setMinimumHeight(40);
    runBtn_->setCursor(Qt::PointingHandCursor);
    runBtn_->setStyleSheet(
        "QPushButton { background: #1a73e8; color: white; border: none; border-radius: 6px; font-weight: 600;"
        " font-size: 14px; padding: 6px 16px; }"
        "QPushButton:hover { background: #1765cc; }"
        "QPushButton:pressed { background: #1557b0; }"
        "QPushButton:disabled { background: #a8c7fa; }");
    lv->addStretch();

    auto* scroll = new QScrollArea;
    scroll->setWidget(left);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // The main button stays visible below the settings.
    auto* leftPane = new QWidget;
    auto* lp = new QVBoxLayout(leftPane);
    lp->setContentsMargins(0, 0, 0, 10);
    lp->setSpacing(6);
    lp->addWidget(scroll, 1);
    auto* runRow = new QHBoxLayout;
    runRow->setContentsMargins(10, 0, 10, 0);
    runRow->addWidget(runBtn_);
    lp->addLayout(runRow);
    leftContent_ = left;
    leftPane_ = leftPane;
    leftScroll_ = scroll;

    // ----- Right panel: preview and log -----
    tabs_ = new QTabWidget;
    auto* preview = new QWidget;
    auto* pv = new QVBoxLayout(preview);
    pv->setContentsMargins(6, 6, 6, 6);
    auto* bar = new QHBoxLayout;
    pageLabel_ = new QLabel;
    pages_ = new QComboBox;
    pages_->setMinimumContentsLength(10);
    pages_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    zoomOutBtn_ = new QToolButton;
    zoomOutBtn_->setText(QString::fromUtf8("\xE2\x88\x92"));
    zoomInBtn_ = new QToolButton;
    zoomInBtn_->setText("+");
    fitBtn_ = new QToolButton;
    search_ = new QLineEdit;
    search_->setClearButtonEnabled(true);
    search_->setMinimumWidth(140);
    search_->setMaximumWidth(220);
    searchInfo_ = new QLabel;
    searchInfo_->setStyleSheet("color: #5f6368;");
    bar->addWidget(pageLabel_);
    bar->addWidget(pages_, 1);
    bar->addSpacing(8);
    bar->addWidget(zoomOutBtn_);
    bar->addWidget(zoomInBtn_);
    bar->addWidget(fitBtn_);
    bar->addSpacing(8);
    bar->addWidget(search_);
    bar->addWidget(searchInfo_);
    bar->addStretch();
    imageBtn_ = new QPushButton;
    folderBtn_ = new QPushButton;
    openBtn_ = new QPushButton;
    openBtn_->setDefault(false);
    bar->addWidget(imageBtn_);
    bar->addWidget(folderBtn_);
    bar->addWidget(openBtn_);
    pv->addLayout(bar);

    previewStack_ = new QStackedWidget;
    welcome_ = new QLabel;
    welcome_->setAlignment(Qt::AlignCenter);
    welcome_->setWordWrap(true);
    welcome_->setTextFormat(Qt::RichText);
    welcome_->setStyleSheet("color: #5f6368; font-size: 14px; background: #fafbfc; border: 1px dashed #c8ccd2;"
                            " border-radius: 8px; padding: 30px;");
    view_ = new DiagramView;
    view_->onSelectionChanged = [this](const QString& id) { onNodeSelected(id); };
    details_ = new QTextBrowser;
    details_->setOpenLinks(false);
    details_->setStyleSheet("QTextBrowser { border: none; border-top: 1px solid #dadce0; background: #ffffff; }");
    auto* split = new QSplitter(Qt::Vertical);
    split->addWidget(view_);
    split->addWidget(details_);
    split->setStretchFactor(0, 5);
    split->setStretchFactor(1, 1);
    split->setSizes({600, 110});
    previewStack_->addWidget(welcome_);
    previewStack_->addWidget(split);
    pv->addWidget(previewStack_, 1);
    tabs_->addTab(preview, QString());

    log_ = new QPlainTextEdit;
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(5000);
    QFont mono("Consolas");
    mono.setStyleHint(QFont::Monospace);
    log_->setFont(mono);
    tabs_->addTab(log_, QString());

    auto* mainSplit = new QSplitter(Qt::Horizontal);
    mainSplit->addWidget(leftPane);
    mainSplit->addWidget(tabs_);
    mainSplit->setStretchFactor(0, 0);
    mainSplit->setStretchFactor(1, 1);
    mainSplit->setCollapsible(0, false);
    mainSplit->setSizes({390, 900});
    setCentralWidget(mainSplit);

    status_ = new QLabel;
    statusBar()->addPermanentWidget(status_, 1);

    // ----- Signals -----
    connect(addFolderBtn_, &QPushButton::clicked, this, [this]() { pickFolder(); });
    connect(addFileBtn_, &QPushButton::clicked, this, [this]() { pickFiles(); });
    connect(removeBtn_, &QToolButton::clicked, this, [this]() { removeSelectedInputs(); });
    connect(clearBtn_, &QToolButton::clicked, this, [this]() {
        inputs_->clear();
        updatePlaceholder();
        suggestOutput();
    });
    connect(modeGroup_, &QButtonGroup::idClicked, this, [this](int) {
        updateModeUi(true);
        suggestOutput();
    });
    connect(format_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { suggestOutput(); });
    connect(output_, &QLineEdit::textEdited, this, [this](const QString& t) { outputAuto_ = t.trimmed().isEmpty(); });
    connect(outputBtn_, &QToolButton::clicked, this, [this]() { pickOutput(); });
    connect(runBtn_, &QPushButton::clicked, this, [this]() { startGeneration(); });
    connect(pages_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) { showPage(i); });
    connect(zoomInBtn_, &QToolButton::clicked, view_, &DiagramView::zoomIn);
    connect(zoomOutBtn_, &QToolButton::clicked, view_, &DiagramView::zoomOut);
    connect(fitBtn_, &QToolButton::clicked, view_, &DiagramView::zoomToFit);
    connect(search_, &QLineEdit::textChanged, this, [this](const QString&) { doSearch(false); });
    connect(search_, &QLineEdit::returnPressed, this, [this]() { doSearch(true); });
    connect(openBtn_, &QPushButton::clicked, this, [this]() { openResult(); });
    connect(folderBtn_, &QPushButton::clicked, this, [this]() { showResultInFolder(); });
    connect(imageBtn_, &QPushButton::clicked, this, [this]() { saveImage(); });
    connect(inputs_->model(), &QAbstractItemModel::rowsInserted, this, [this]() { updatePlaceholder(); });
    connect(inputs_->model(), &QAbstractItemModel::rowsRemoved, this, [this]() { updatePlaceholder(); });
    auto* del = new QShortcut(QKeySequence::Delete, inputs_);
    del->setContext(Qt::WidgetShortcut);
    connect(del, &QShortcut::activated, this, [this]() { removeSelectedInputs(); });

    resize(1280, 800);
}

void MainWindow::buildMenus() {
    fileMenu_ = menuBar()->addMenu(QString());
    actAddFolder_ = fileMenu_->addAction(QString(), this, [this]() { pickFolder(); });
    actAddFolder_->setShortcut(QKeySequence::Open);
    actAddFile_ = fileMenu_->addAction(QString(), this, [this]() { pickFiles(); });
    fileMenu_->addSeparator();
    actRun_ = fileMenu_->addAction(QString(), this, [this]() { startGeneration(); });
    actRun_->setShortcuts({QKeySequence(Qt::Key_F5), QKeySequence(Qt::CTRL | Qt::Key_Return)});
    actOpen_ = fileMenu_->addAction(QString(), this, [this]() { openResult(); });
    actOpen_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O));
    actShowFolder_ = fileMenu_->addAction(QString(), this, [this]() { showResultInFolder(); });
    actImage_ = fileMenu_->addAction(QString(), this, [this]() { saveImage(); });
    fileMenu_->addSeparator();
    actQuit_ = fileMenu_->addAction(QString(), this, [this]() { close(); });
    actQuit_->setShortcut(QKeySequence::Quit);

    viewMenu_ = menuBar()->addMenu(QString());
    actZoomIn_ = viewMenu_->addAction(QString(), view_, &DiagramView::zoomIn);
    actZoomIn_->setShortcuts({QKeySequence::ZoomIn, QKeySequence(Qt::CTRL | Qt::Key_Equal)});
    actZoomOut_ = viewMenu_->addAction(QString(), view_, &DiagramView::zoomOut);
    actZoomOut_->setShortcut(QKeySequence::ZoomOut);
    actFit_ = viewMenu_->addAction(QString(), view_, &DiagramView::zoomToFit);
    actFit_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    viewMenu_->addSeparator();
    langMenu_ = viewMenu_->addMenu(QString());
    auto* langs = new QActionGroup(this);
    actRu_ = langMenu_->addAction(QString::fromUtf8("Русский"), this, [this]() { setLanguage(1); });
    actEn_ = langMenu_->addAction("English", this, [this]() { setLanguage(0); });
    actRu_->setCheckable(true);
    actEn_->setCheckable(true);
    langs->addAction(actRu_);
    langs->addAction(actEn_);

    helpMenu_ = menuBar()->addMenu(QString());
    actDocs_ = helpMenu_->addAction(QString(), this, [this]() {
        QString path = language() == Lang::Ru ? "/blob/main/docs/ru/README.md" : "#readme";
        QDesktopServices::openUrl(QUrl(QString(kRepoUrl) + path));
    });
    actDocs_->setShortcut(QKeySequence::HelpContents);
    actIssue_ = helpMenu_->addAction(QString(), this, []() {
        QDesktopServices::openUrl(QUrl(QString(kRepoUrl) + "/issues/new/choose"));
    });
    helpMenu_->addSeparator();
    actAbout_ = helpMenu_->addAction(QString(), this, [this]() { showAbout(); });

    auto* find = new QShortcut(QKeySequence::Find, this);
    connect(find, &QShortcut::activated, this, [this]() {
        tabs_->setCurrentIndex(0);
        search_->setFocus();
        search_->selectAll();
    });
}

void MainWindow::retranslate() {
    setWindowTitle("dag2drawio");
    srcBox_->setTitle(L("1. Sources"));
    dropHint_->setText(L("Drop folders or .sql / .py files here"));
    addFolderBtn_->setText(L("Add folder..."));
    addFileBtn_->setText(L("Add files..."));
    removeBtn_->setToolTip(L("Remove the selected items (Delete)"));
    clearBtn_->setToolTip(L("Clear the list"));
    modeBox_->setTitle(L("2. What to document"));
    modeAll_->setText(L("DAGs and SQL"));
    modeSql_->setText(L("SQL only (table lineage)"));
    modeDag_->setText(L("DAGs only (task structure)"));
    lookBox_->setTitle(L("3. Diagram"));
    directionLabel_->setText(L("Direction"));
    direction_->setItemText(0, L("Left to right"));
    direction_->setItemText(1, L("Top to bottom"));
    groupLabel_->setText(L("Group tables"));
    group_->setItemText(0, L("by schema"));
    group_->setItemText(1, L("by file"));
    group_->setItemText(2, L("no groups"));
    split_->setText(L("One page per DAG"));
    flow_->setText(L("Data flow page"));
    flow_->setToolTip(L("A first page where each DAG is one block between the tables, Kafka topics and S3 it reads and writes. Added when there are two or more DAGs."));
    mergeTech_->setText(L("Merge x_tmp, x_local into x"));
    mergeTech_->setToolTip(L("Technical copies of a table (_tmp, _tmp_local, _local, _new, _old, _bak ...) are shown as the table itself."));
    legend_->setText(L("Legend"));
    edgeLabels_->setText(L("Statement types on SQL links"));
    queries_->setText(L("Show SELECT queries that write nothing"));
    allPython_->setText(L("Parse every .py file"));
    allPython_->setToolTip(L("By default only files that mention airflow, prefect, dagster, DAG( or @task are parsed."));
    excludeLabel_->setText(L("Skip"));
    excludes_->setPlaceholderText(L("for example: tests, *_old.sql"));
    excludes_->setToolTip(L("Comma separated. A path is skipped if it contains the text or matches the * ? mask."));
    outBox_->setTitle(L("4. Result"));
    formatLabel_->setText(L("Format"));
    output_->setPlaceholderText(L("File for the diagram"));
    outputBtn_->setToolTip(L("Choose where to save"));
    runBtn_->setText(L("Create diagram"));
    tabs_->setTabText(0, L("Diagram"));
    tabs_->setTabText(1, L("Log"));
    pageLabel_->setText(L("Page"));
    zoomOutBtn_->setToolTip(L("Zoom out"));
    zoomInBtn_->setToolTip(L("Zoom in"));
    fitBtn_->setText(L("Fit"));
    fitBtn_->setToolTip(L("Fit to window"));
    search_->setPlaceholderText(L("Find a task or table"));
    imageBtn_->setText(L("Save PNG..."));
    folderBtn_->setText(L("Show in folder"));
    openBtn_->setText(L("Open in draw.io"));
    welcome_->setText("<p style='font-size:18px; color:#202124'><b>" + L("Drop a folder with DAGs or SQL here") +
                      "</b></p><p>" + L("or add it with the buttons on the left, then press <b>Create diagram</b>.") +
                      "</p><p style='font-size:12px'>" +
                      L("Nothing is executed and nothing is sent anywhere: the code is only read.") + "</p>");

    fileMenu_->setTitle(L("&File"));
    actAddFolder_->setText(L("Add folder..."));
    actAddFile_->setText(L("Add files..."));
    actRun_->setText(L("Create diagram"));
    actOpen_->setText(L("Open in draw.io"));
    actShowFolder_->setText(L("Show in folder"));
    actImage_->setText(L("Save PNG..."));
    actQuit_->setText(L("Exit"));
    viewMenu_->setTitle(L("&View"));
    actZoomIn_->setText(L("Zoom in"));
    actZoomOut_->setText(L("Zoom out"));
    actFit_->setText(L("Fit to window"));
    langMenu_->setTitle(L("Language"));
    actRu_->setChecked(language() == Lang::Ru);
    actEn_->setChecked(language() == Lang::En);
    helpMenu_->setTitle(L("&Help"));
    actDocs_->setText(L("Documentation"));
    actIssue_->setText(L("Report a problem"));
    actAbout_->setText(L("About dag2drawio"));

    updateModeUi(false);
    if (hasStats_) {
        const auto& s = lastStats_;
        QStringList parts;
        if (mode() != d2d::Mode::Sql) parts << L("DAGs") + ": " + QString::number(s.dags) << L("tasks") + ": " + QString::number(s.tasks);
        if (mode() != d2d::Mode::Dag || s.tables > 0) parts << L("tables") + ": " + QString::number(s.tables);
        parts << L("links") + ": " + QString::number(s.edges) << L("pages") + ": " + QString::number(s.pages);
        status_->setText(parts.join("  \xC2\xB7  "));
    } else {
        status_->setText(L("Ready"));
    }
    fitLeftPane();
}

// The settings panel is never narrower than its content, so nothing is cut off
// with large fonts or a long translation.
void MainWindow::fitLeftPane() {
    if (!leftContent_ || !leftPane_ || !leftScroll_) return;
    leftContent_->adjustSize();
    int need = leftContent_->minimumSizeHint().width() + leftScroll_->verticalScrollBar()->sizeHint().width() + 4;
    leftPane_->setMinimumWidth(std::max(370, need));
}

void MainWindow::setLanguage(int lang) {
    gui::setLanguage(lang == 1 ? Lang::Ru : Lang::En);
    retranslate();
    QSettings().setValue("language", lang == 1 ? "ru" : "en");
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------
void MainWindow::loadSettings() {
    QSettings st;
    setMode(static_cast<d2d::Mode>(st.value("mode", 0).toInt()));
    direction_->setCurrentIndex(st.value("direction", 0).toInt());
    group_->setCurrentIndex(st.value("group", 0).toInt());
    split_->setChecked(st.value("split", false).toBool());
    flow_->setChecked(st.value("flow", true).toBool());
    mergeTech_->setChecked(st.value("mergeTechTables", true).toBool());
    legend_->setChecked(st.value("legend", true).toBool());
    edgeLabels_->setChecked(st.value("edgeLabels", false).toBool());
    queries_->setChecked(st.value("queries", true).toBool());
    allPython_->setChecked(st.value("allPython", false).toBool());
    excludes_->setText(st.value("excludes").toString());
    format_->setCurrentIndex(st.value("format", 0).toInt());
    lastDir_ = st.value("lastDir").toString();
    updateModeUi(true);
    if (st.contains("taskSql")) taskSql_->setChecked(st.value("taskSql").toBool());
    if (st.contains("geometry")) restoreGeometry(st.value("geometry").toByteArray());
}

void MainWindow::saveSettings() {
    QSettings st;
    st.setValue("mode", static_cast<int>(mode()));
    st.setValue("direction", direction_->currentIndex());
    st.setValue("group", group_->currentIndex());
    st.setValue("split", split_->isChecked());
    st.setValue("flow", flow_->isChecked());
    st.setValue("mergeTechTables", mergeTech_->isChecked());
    st.setValue("legend", legend_->isChecked());
    st.setValue("edgeLabels", edgeLabels_->isChecked());
    st.setValue("queries", queries_->isChecked());
    st.setValue("allPython", allPython_->isChecked());
    st.setValue("excludes", excludes_->text());
    st.setValue("format", format_->currentIndex());
    st.setValue("taskSql", taskSql_->isChecked());
    st.setValue("lastDir", lastDir_);
    st.setValue("geometry", saveGeometry());
}

// ---------------------------------------------------------------------------
// Mode and options
// ---------------------------------------------------------------------------
d2d::Mode MainWindow::mode() const {
    int id = modeGroup_->checkedId();
    return id < 0 ? d2d::Mode::All : static_cast<d2d::Mode>(id);
}

void MainWindow::setMode(d2d::Mode m) {
    switch (m) {
        case d2d::Mode::Sql: modeSql_->setChecked(true); break;
        case d2d::Mode::Dag: modeDag_->setChecked(true); break;
        default: modeAll_->setChecked(true); break;
    }
}

void MainWindow::updateModeUi(bool resetTaskSql) {
    const d2d::Mode m = mode();
    switch (m) {
        case d2d::Mode::Sql:
            modeHelp_->setText(L("Which statements read and write which tables. SQL files and the SQL of DAG tasks; DAGs are not drawn."));
            taskSql_->setText(L("Include SQL from DAG tasks (sql=, query=)"));
            break;
        case d2d::Mode::Dag:
            modeHelp_->setText(L("Tasks, task groups, dependencies and links between DAGs. Tables are not drawn."));
            taskSql_->setText(L("Show the tables that tasks read and write"));
            break;
        default:
            modeHelp_->setText(L("A page with DAGs and a page with the SQL data lineage. Tasks that run SQL are linked to tables."));
            taskSql_->setText(L("Link tasks to the tables of their SQL"));
            break;
    }
    if (resetTaskSql) taskSql_->setChecked(m != d2d::Mode::Dag);
    const bool dags = m != d2d::Mode::Sql;
    const bool sql = m != d2d::Mode::Dag;
    split_->setEnabled(dags);
    flow_->setEnabled(dags);
    allPython_->setEnabled(dags || taskSql_->isChecked());
    group_->setEnabled(sql);
    groupLabel_->setEnabled(sql);
    queries_->setEnabled(sql);
    edgeLabels_->setEnabled(sql || taskSql_->isChecked());
}

QString MainWindow::outputExtension() const {
    switch (format_->currentIndex()) {
        case 1: return ".mmd";
        case 2: return ".json";
        default: return ".drawio";
    }
}

void MainWindow::suggestOutput() {
    if (!outputAuto_) {
        // Keep the user's file name, but follow the format.
        QString cur = output_->text().trimmed();
        if (cur.isEmpty()) return;
        QFileInfo fi(cur);
        QString ext = outputExtension();
        if (!cur.endsWith(ext, Qt::CaseInsensitive)) {
            QString base = fi.suffix().isEmpty() ? cur : cur.left(cur.size() - fi.suffix().size() - 1);
            output_->setText(base + ext);
        }
        return;
    }
    const QStringList in = inputs();
    if (in.isEmpty()) {
        output_->clear();
        return;
    }
    QFileInfo first(in.first());
    QString dir = first.isDir() ? first.absoluteFilePath() : first.absolutePath();
    QString name = first.isDir() ? first.fileName() : first.completeBaseName();
    if (name.isEmpty()) name = "dag2drawio";
    if (in.size() > 1) name = "dag2drawio";
    QString suffix = mode() == d2d::Mode::Sql ? "-sql" : (mode() == d2d::Mode::Dag ? "-dags" : "");
    output_->setText(nativePath(QDir(dir).filePath(name + suffix + outputExtension())));
}

bool MainWindow::collectOptions(d2d::Options& opt, QString& error) {
    const QStringList in = inputs();
    if (in.isEmpty()) {
        error = L("Add a folder or a file first.");
        return false;
    }
    for (const auto& p : in) opt.inputs.push_back(ss(p));
    QString out = output_->text().trimmed();
    if (out.isEmpty()) {
        suggestOutput();
        out = output_->text().trimmed();
    }
    if (out.isEmpty()) {
        error = L("Choose the output file.");
        return false;
    }
    opt.output = ss(QDir::fromNativeSeparators(out));
    opt.mode = mode();
    opt.format = format_->currentIndex() == 1 ? "mermaid" : (format_->currentIndex() == 2 ? "json" : "drawio");
    opt.leftToRight = direction_->currentIndex() == 0;
    opt.sqlGroup = group_->currentIndex() == 1 ? "file" : (group_->currentIndex() == 2 ? "none" : "schema");
    opt.split = split_->isChecked();
    opt.flow = flow_->isChecked();
    opt.mergeTechTables = mergeTech_->isChecked();
    opt.legend = legend_->isChecked();
    opt.edgeLabels = edgeLabels_->isChecked();
    opt.queries = queries_->isChecked();
    opt.allPython = allPython_->isChecked();
    opt.taskSql = taskSql_->isChecked() ? 1 : 0;
    for (const auto& part : excludes_->text().split(',', Qt::SkipEmptyParts)) {
        QString p = part.trimmed();
        if (!p.isEmpty()) opt.excludes.push_back(ss(p));
    }
    return true;
}

// ---------------------------------------------------------------------------
// Inputs
// ---------------------------------------------------------------------------
QStringList MainWindow::inputs() const {
    QStringList out;
    for (int i = 0; i < inputs_->count(); ++i) out << inputs_->item(i)->data(Qt::UserRole).toString();
    return out;
}

void MainWindow::addInputs(const QStringList& paths) {
    QStringList existing = inputs();
    for (const QString& raw : paths) {
        if (raw.trimmed().isEmpty()) continue;
        QFileInfo fi(raw);
        QString abs = fi.absoluteFilePath();
        if (existing.contains(abs, Qt::CaseInsensitive)) continue;
        auto* item = new QListWidgetItem(nativePath(abs));
        item->setData(Qt::UserRole, abs);
        item->setToolTip(nativePath(abs));
        item->setIcon(style()->standardIcon(fi.isDir() ? QStyle::SP_DirIcon : QStyle::SP_FileIcon));
        inputs_->addItem(item);
        existing << abs;
        lastDir_ = fi.isDir() ? abs : fi.absolutePath();
    }
    suggestOutput();
}

void MainWindow::removeSelectedInputs() {
    qDeleteAll(inputs_->selectedItems());
    suggestOutput();
}

void MainWindow::updatePlaceholder() {
    dropHint_->setVisible(inputs_->count() == 0);
    dropHint_->setGeometry(inputs_->viewport()->rect().adjusted(8, 4, -8, -4));
}

void MainWindow::pickFolder() {
    QString dir = QFileDialog::getExistingDirectory(this, L("Folder with DAGs or SQL"), lastDir_);
    if (!dir.isEmpty()) addInputs({dir});
}

void MainWindow::pickFiles() {
    QStringList files = QFileDialog::getOpenFileNames(
        this, L("SQL or Python files"), lastDir_,
        L("SQL and Python") + " (*.sql *.hql *.ddl *.dml *.psql *.pgsql *.tsql *.bql *.py);;" + L("All files") + " (*)");
    if (!files.isEmpty()) addInputs(files);
}

void MainWindow::pickOutput() {
    QString filter;
    switch (format_->currentIndex()) {
        case 1: filter = "Mermaid (*.mmd *.md)"; break;
        case 2: filter = "JSON (*.json)"; break;
        default: filter = "draw.io (*.drawio)"; break;
    }
    QString start = output_->text().trimmed();
    if (start.isEmpty()) start = lastDir_;
    QString f = QFileDialog::getSaveFileName(this, L("Save the diagram as"), start, filter);
    if (f.isEmpty()) return;
    output_->setText(nativePath(f));
    outputAuto_ = false;
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasUrls()) event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* event) {
    QStringList paths;
    for (const QUrl& u : event->mimeData()->urls()) {
        if (u.isLocalFile()) paths << u.toLocalFile();
    }
    if (!paths.isEmpty()) {
        addInputs(paths);
        event->acceptProposedAction();
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    saveSettings();
    if (worker_) worker_->wait();
    QMainWindow::closeEvent(event);
}

// ---------------------------------------------------------------------------
// Running
// ---------------------------------------------------------------------------
void MainWindow::log(const QString& line) { log_->appendPlainText(line); }

void MainWindow::setBusy(bool busy) {
    runBtn_->setEnabled(!busy);
    actRun_->setEnabled(!busy);
    runBtn_->setText(busy ? L("Working...") : L("Create diagram"));
    if (busy) {
        QApplication::setOverrideCursor(Qt::BusyCursor);
    } else {
        QApplication::restoreOverrideCursor();
    }
}

void MainWindow::startGeneration() {
    if (worker_) return;
    d2d::Options opt;
    QString error;
    if (!collectOptions(opt, error)) {
        QMessageBox::information(this, "dag2drawio", error);
        return;
    }
    saveSettings();
    setBusy(true);
    status_->setText(L("Reading files..."));
    log(QString("[%1] %2 %3 (%4)")
            .arg(QTime::currentTime().toString("HH:mm:ss"), L("Start:"), inputs().join("; "), qs(d2d::modeName(opt.mode))));
    worker_ = QThread::create([this, opt]() {
        RunResult r = runAnalysis(opt);
        QMetaObject::invokeMethod(this, [this, r]() mutable { onFinished(std::move(r)); }, Qt::QueuedConnection);
    });
    connect(worker_, &QThread::finished, worker_, &QObject::deleteLater);
    connect(worker_, &QThread::finished, this, [this]() { worker_ = nullptr; });
    worker_->start(QThread::LowPriority);
}

void MainWindow::onFinished(RunResult r) {
    setBusy(false);
    for (auto& line : r.log) log(qs(line));
    if (!r.ok) {
        QString msg = coreMessage(r.error);
        log(L("Error:") + " " + msg);
        status_->setText(L("Error:") + " " + msg);
        QMessageBox::warning(this, "dag2drawio", msg);
        return;
    }
    lastOutput_ = qs(r.stats.outputPath);
    lastStats_ = r.stats;
    hasStats_ = true;
    log(L("Written:") + " " + nativePath(lastOutput_) + QString(" (%1 s)").arg(r.seconds, 0, 'f', 2));
    retranslate();  // refreshes the status line

    pagesData_ = std::move(r.pages);
    previewLeftToRight_ = r.leftToRight;
    {
        QSignalBlocker block(pages_);
        pages_->clear();
        for (const auto& p : pagesData_) {
            pages_->addItem(QString("%1 (%2)").arg(L(p.name.c_str())).arg(p.nodes().size()));
        }
    }
    previewStack_->setCurrentIndex(1);
    tabs_->setCurrentIndex(0);
    showPage(0);
}

void MainWindow::showPage(int index) {
    if (index < 0 || index >= static_cast<int>(pagesData_.size())) {
        view_->clearGraph();
        return;
    }
    view_->showGraph(pagesData_[static_cast<size_t>(index)], previewLeftToRight_);
    details_->setHtml("<span style='color:#5f6368'>" +
                      L("Click a shape to see its details and links. Wheel: zoom, drag: move.") + "</span>");
    if (!search_->text().trimmed().isEmpty()) doSearch(false);
}

void MainWindow::onNodeSelected(const QString& id) {
    if (id.isEmpty()) {
        details_->setHtml("<span style='color:#5f6368'>" +
                          L("Click a shape to see its details and links. Wheel: zoom, drag: move.") + "</span>");
        return;
    }
    details_->setHtml(view_->describe(id));
}

void MainWindow::doSearch(bool next) {
    if (!view_->hasGraph()) return;
    QString t = search_->text().trimmed();
    int n = view_->search(t, next);
    if (t.isEmpty()) searchInfo_->clear();
    else searchInfo_->setText(n == 0 ? L("not found") : QString::number(n) + " " + L("found"));
}

// ---------------------------------------------------------------------------
// Result actions
// ---------------------------------------------------------------------------
void MainWindow::openResult() {
    if (lastOutput_.isEmpty() || !QFileInfo::exists(lastOutput_)) {
        QMessageBox::information(this, "dag2drawio", L("Create the diagram first."));
        return;
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(lastOutput_))) {
        auto answer = QMessageBox::question(
            this, "dag2drawio",
            L("No program is set to open .drawio files. Install draw.io Desktop or open the file at app.diagrams.net. "
              "Open the draw.io web site?"));
        if (answer == QMessageBox::Yes) QDesktopServices::openUrl(QUrl("https://app.diagrams.net/"));
    }
}

void MainWindow::showResultInFolder() {
    if (lastOutput_.isEmpty()) return;
    QFileInfo fi(lastOutput_);
#if defined(Q_OS_WIN)
    QProcess::startDetached("explorer.exe", {"/select,", nativePath(fi.absoluteFilePath())});
#elif defined(Q_OS_MACOS)
    QProcess::startDetached("open", {"-R", fi.absoluteFilePath()});
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absolutePath()));
#endif
}

void MainWindow::saveImage() {
    if (!view_->hasGraph()) {
        QMessageBox::information(this, "dag2drawio", L("Create the diagram first."));
        return;
    }
    QString base = lastOutput_.isEmpty() ? QDir(lastDir_).filePath("diagram") : lastOutput_;
    QFileInfo fi(base);
    QString suggestion = QDir(fi.absolutePath()).filePath(fi.completeBaseName() + "-" +
                                                          QString::number(pages_->currentIndex() + 1) + ".png");
    QString f = QFileDialog::getSaveFileName(this, L("Save PNG..."), nativePath(suggestion), "PNG (*.png)");
    if (f.isEmpty()) return;
    QImage img = view_->toImage();
    if (img.isNull() || !img.save(f, "PNG")) {
        QMessageBox::warning(this, "dag2drawio", L("Cannot save the image."));
        return;
    }
    log(L("Image saved:") + " " + nativePath(f));
}

void MainWindow::showAbout() {
    QMessageBox box(this);
    box.setWindowTitle(L("About dag2drawio"));
    box.setIconPixmap(windowIcon().pixmap(64, 64));
    box.setTextFormat(Qt::RichText);
    box.setText(QString("<h3>dag2drawio %1</h3><p>%2</p><p>%3</p><p><a href='%4'>%4</a><br>MIT License</p>")
                    .arg(qs(d2d::kVersion), L("Documents SQL and Python DAGs (Airflow, Prefect, Dagster, dbt) as draw.io diagrams."),
                         L("Works offline. Nothing is executed and nothing is sent anywhere."), kRepoUrl));
    box.exec();
}

// ---------------------------------------------------------------------------
// Self test (used by ctest with QT_QPA_PLATFORM=offscreen)
// ---------------------------------------------------------------------------
int MainWindow::selfTest(const QStringList& in, const QString& output) {
    addInputs(in);
    output_->setText(output);
    outputAuto_ = false;
    int failures = 0;
    for (d2d::Mode m : {d2d::Mode::All, d2d::Mode::Sql, d2d::Mode::Dag}) {
        setMode(m);
        updateModeUi(true);
        d2d::Options opt;
        QString error;
        if (!collectOptions(opt, error)) {
            fprintf(stderr, "self-test: %s\n", error.toUtf8().constData());
            return 1;
        }
        RunResult r = runAnalysis(opt);
        if (!r.ok) {
            fprintf(stderr, "self-test (%s): %s\n", d2d::modeName(m), r.error.c_str());
            ++failures;
            continue;
        }
        onFinished(std::move(r));
        for (int i = 0; i < pages_->count(); ++i) {
            pages_->setCurrentIndex(i);
            QImage img = view_->toImage(1200);
            if (img.isNull()) {
                fprintf(stderr, "self-test (%s): empty preview on page %d\n", d2d::modeName(m), i);
                ++failures;
            }
        }
        if (view_->search("a") < 0) ++failures;
        view_->search(QString());
        fprintf(stderr, "self-test (%s): %d page(s) ok\n", d2d::modeName(m), pages_->count());
        // Optional screenshots of the window, for example for the documentation.
        const QString shots = qEnvironmentVariable("D2D_SCREENSHOT_DIR");
        if (!shots.isEmpty()) {
            search_->clear();
            pages_->setCurrentIndex(std::clamp(qEnvironmentVariableIntValue("D2D_SCREENSHOT_PAGE"), 0, pages_->count() - 1));
            resize(1360, 820);
            show();
            QApplication::processEvents();
            if (qEnvironmentVariableIsSet("D2D_SCREENSHOT_FIT")) view_->zoomToFit();
            else view_->zoomToReadable();
            const QString sel = qEnvironmentVariable(m == d2d::Mode::Sql ? "D2D_SCREENSHOT_SELECT_SQL" : "D2D_SCREENSHOT_SELECT");
            if (!sel.isEmpty()) view_->selectNode(sel);
            QApplication::processEvents();
            QString file = QDir(shots).filePath(QString("gui-%1-%2.png").arg(language() == Lang::Ru ? "ru" : "en", d2d::modeName(m)));
            if (!grab().save(file)) ++failures;
        }
    }
    return failures == 0 ? 0 : 1;
}

}  // namespace gui
