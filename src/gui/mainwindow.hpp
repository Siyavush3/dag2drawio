// SPDX-License-Identifier: MIT
#pragma once

#include <QMainWindow>
#include <QString>
#include <QStringList>
#include <string>
#include <vector>

#include "app.hpp"
#include "graph.hpp"

class QAction;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QStackedWidget;
class QScrollArea;
class QTabWidget;
class QTextBrowser;
class QThread;
class QToolButton;

namespace gui {

class DiagramView;

// Result of one analysis run (made in a worker thread).
struct RunResult {
    bool ok = false;
    std::string error;
    d2d::RunStats stats;
    std::vector<d2d::Graph> pages;
    std::vector<std::string> log;
    bool leftToRight = true;
    double seconds = 0;
};

// Runs collect, analyze, render and write. Safe to call from any thread.
RunResult runAnalysis(const d2d::Options& opt);

class MainWindow : public QMainWindow {
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void addInputs(const QStringList& paths);
    void startGeneration();

    // Runs the analysis synchronously on `inputs`, fills the preview and writes `output`.
    // Used by the automatic GUI test. Returns 0 on success.
    int selfTest(const QStringList& inputs, const QString& output);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    void buildUi();
    void buildMenus();
    void retranslate();
    void fitLeftPane();
    void loadSettings();
    void saveSettings();
    void setLanguage(int lang);

    d2d::Mode mode() const;
    void setMode(d2d::Mode m);
    void updateModeUi(bool resetTaskSql);
    void suggestOutput();
    QString outputExtension() const;
    bool collectOptions(d2d::Options& opt, QString& error);

    void pickFolder();
    void pickFiles();
    void pickOutput();
    void removeSelectedInputs();
    void openResult();
    void showResultInFolder();
    void saveImage();
    void showAbout();

    void onFinished(RunResult result);
    void showPage(int index);
    void onNodeSelected(const QString& id);
    void doSearch(bool next);
    void log(const QString& line);
    void setBusy(bool busy);
    void updatePlaceholder();
    QStringList inputs() const;

    // Sources
    QGroupBox* srcBox_ = nullptr;
    QListWidget* inputs_ = nullptr;
    QLabel* dropHint_ = nullptr;
    QPushButton* addFolderBtn_ = nullptr;
    QPushButton* addFileBtn_ = nullptr;
    QToolButton* removeBtn_ = nullptr;
    QToolButton* clearBtn_ = nullptr;
    // Mode
    QGroupBox* modeBox_ = nullptr;
    QButtonGroup* modeGroup_ = nullptr;
    QRadioButton* modeAll_ = nullptr;
    QRadioButton* modeSql_ = nullptr;
    QRadioButton* modeDag_ = nullptr;
    QLabel* modeHelp_ = nullptr;
    QCheckBox* taskSql_ = nullptr;
    // Diagram
    QGroupBox* lookBox_ = nullptr;
    QLabel* directionLabel_ = nullptr;
    QComboBox* direction_ = nullptr;
    QLabel* groupLabel_ = nullptr;
    QComboBox* group_ = nullptr;
    QCheckBox* split_ = nullptr;
    QCheckBox* flow_ = nullptr;
    QCheckBox* mergeTech_ = nullptr;
    QCheckBox* legend_ = nullptr;
    QCheckBox* edgeLabels_ = nullptr;
    QCheckBox* queries_ = nullptr;
    QCheckBox* allPython_ = nullptr;
    QLabel* excludeLabel_ = nullptr;
    QLineEdit* excludes_ = nullptr;
    // Output
    QGroupBox* outBox_ = nullptr;
    QLabel* formatLabel_ = nullptr;
    QComboBox* format_ = nullptr;
    QLineEdit* output_ = nullptr;
    QToolButton* outputBtn_ = nullptr;
    QPushButton* runBtn_ = nullptr;
    // Right side
    QTabWidget* tabs_ = nullptr;
    QWidget* leftContent_ = nullptr;
    QWidget* leftPane_ = nullptr;
    QScrollArea* leftScroll_ = nullptr;
    QStackedWidget* previewStack_ = nullptr;
    QLabel* welcome_ = nullptr;
    QLabel* pageLabel_ = nullptr;
    QComboBox* pages_ = nullptr;
    QToolButton* zoomOutBtn_ = nullptr;
    QToolButton* zoomInBtn_ = nullptr;
    QToolButton* fitBtn_ = nullptr;
    QLineEdit* search_ = nullptr;
    QLabel* searchInfo_ = nullptr;
    QPushButton* openBtn_ = nullptr;
    QPushButton* folderBtn_ = nullptr;
    QPushButton* imageBtn_ = nullptr;
    DiagramView* view_ = nullptr;
    QTextBrowser* details_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    QLabel* status_ = nullptr;
    // Menus
    QMenu* fileMenu_ = nullptr;
    QMenu* viewMenu_ = nullptr;
    QMenu* langMenu_ = nullptr;
    QMenu* helpMenu_ = nullptr;
    QAction* actAddFolder_ = nullptr;
    QAction* actAddFile_ = nullptr;
    QAction* actRun_ = nullptr;
    QAction* actOpen_ = nullptr;
    QAction* actShowFolder_ = nullptr;
    QAction* actImage_ = nullptr;
    QAction* actQuit_ = nullptr;
    QAction* actZoomIn_ = nullptr;
    QAction* actZoomOut_ = nullptr;
    QAction* actFit_ = nullptr;
    QAction* actRu_ = nullptr;
    QAction* actEn_ = nullptr;
    QAction* actDocs_ = nullptr;
    QAction* actIssue_ = nullptr;
    QAction* actAbout_ = nullptr;

    QThread* worker_ = nullptr;
    std::vector<d2d::Graph> pagesData_;
    bool previewLeftToRight_ = true;
    QString lastOutput_;
    QString lastDir_;
    bool outputAuto_ = true;
    bool settingOutput_ = false;
    d2d::RunStats lastStats_;
    bool hasStats_ = false;
};

}  // namespace gui
