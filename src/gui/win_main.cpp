// SPDX-License-Identifier: MIT
// dag2drawio for Windows: a small native window over the same core as the CLI.
// Pure Win32, no frameworks, so it starts fast and runs on old machines.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <string>
#include <vector>

#include "app.hpp"
#include "util.hpp"

namespace {

enum : int {
    IDC_INPUT = 101,
    IDC_BROWSE_DIR,
    IDC_BROWSE_FILE,
    IDC_OUTPUT,
    IDC_BROWSE_OUT,
    IDC_SQL,
    IDC_PY,
    IDC_SPLIT,
    IDC_TASKSQL,
    IDC_LEGEND,
    IDC_DIRECTION,
    IDC_GROUP,
    IDC_FORMAT,
    IDC_RUN,
    IDC_OPEN,
    IDC_FOLDER,
    IDC_LOG,
    IDC_LABEL
};

struct Strings {
    const wchar_t* title;
    const wchar_t* input;
    const wchar_t* folder;
    const wchar_t* file;
    const wchar_t* output;
    const wchar_t* saveAs;
    const wchar_t* sql;
    const wchar_t* python;
    const wchar_t* split;
    const wchar_t* taskSql;
    const wchar_t* legend;
    const wchar_t* direction;
    const wchar_t* lr;
    const wchar_t* tb;
    const wchar_t* group;
    const wchar_t* bySchema;
    const wchar_t* byFile;
    const wchar_t* noGroup;
    const wchar_t* format;
    const wchar_t* run;
    const wchar_t* open;
    const wchar_t* openFolder;
    const wchar_t* hint;
    const wchar_t* noInput;
    const wchar_t* noOutput;
    const wchar_t* done;
    const wchar_t* failed;
    const wchar_t* cannotOpen;
    const wchar_t* pickFolder;
    const wchar_t* pickFile;
};

const Strings kEn = {
    L"dag2drawio",
    L"Source folder or file (.sql, .py):",
    L"Folder...",
    L"File...",
    L"Save diagram to:",
    L"Save as...",
    L"SQL files",
    L"Python DAGs (Airflow, Prefect, Dagster)",
    L"One page per DAG",
    L"Link SQL used by tasks to tables",
    L"Add legend",
    L"Direction:",
    L"Left to right",
    L"Top to bottom",
    L"Group tables:",
    L"by schema",
    L"by file",
    L"no grouping",
    L"Format:",
    L"Create diagram",
    L"Open diagram",
    L"Show in folder",
    L"Drop a folder or files here, or use the buttons above. Everything runs locally: nothing is executed and nothing is sent anywhere.\r\n",
    L"Choose a folder or a file first.",
    L"Choose where to save the diagram.",
    L"Done",
    L"Error",
    L"Could not open the file. Install draw.io Desktop (https://www.drawio.com) or open the file at app.diagrams.net.",
    L"Folder with SQL / DAG code",
    L"SQL or Python files",
};

const Strings kRu = {
    L"dag2drawio",
    L"Папка или файл с кодом (.sql, .py):",
    L"Папка...",
    L"Файл...",
    L"Сохранить схему в:",
    L"Сохранить как...",
    L"SQL-файлы",
    L"Python DAG (Airflow, Prefect, Dagster)",
    L"Каждый DAG на отдельной странице",
    L"Связать SQL задач с таблицами",
    L"Добавить легенду",
    L"Направление:",
    L"Слева направо",
    L"Сверху вниз",
    L"Группировать таблицы:",
    L"по схеме",
    L"по файлу",
    L"без группировки",
    L"Формат:",
    L"Создать схему",
    L"Открыть схему",
    L"Показать в папке",
    L"Перетащите сюда папку или файлы или нажмите кнопки выше. Всё работает локально: код не запускается и никуда не отправляется.\r\n",
    L"Сначала выберите папку или файл.",
    L"Укажите, куда сохранить схему.",
    L"Готово",
    L"Ошибка",
    L"Не удалось открыть файл. Установите draw.io Desktop (https://www.drawio.com) или откройте файл на app.diagrams.net.",
    L"Папка с SQL / DAG кодом",
    L"SQL или Python файлы",
};

const Strings* S = &kEn;
HFONT gFont = nullptr;
HWND gWnd = nullptr;
int gDpi = 96;
std::wstring gLastOutput;
std::vector<std::wstring> gExtraInputs;  // more dropped files

int px(int v) { return MulDiv(v, gDpi, 96); }

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

HWND item(int id) { return GetDlgItem(gWnd, id); }

std::wstring getText(int id) {
    HWND h = item(id);
    int len = GetWindowTextLengthW(h);
    std::wstring s(static_cast<size_t>(len) + 1, L'\0');
    GetWindowTextW(h, &s[0], len + 1);
    s.resize(static_cast<size_t>(len));
    return s;
}

void setText(int id, const std::wstring& s) { SetWindowTextW(item(id), s.c_str()); }
bool checked(int id) { return SendMessageW(item(id), BM_GETCHECK, 0, 0) == BST_CHECKED; }
void setChecked(int id, bool v) { SendMessageW(item(id), BM_SETCHECK, v ? BST_CHECKED : BST_UNCHECKED, 0); }

void appendLog(const std::wstring& line) {
    HWND h = item(IDC_LOG);
    int len = GetWindowTextLengthW(h);
    SendMessageW(h, EM_SETSEL, static_cast<WPARAM>(len), static_cast<LPARAM>(len));
    std::wstring text = line;
    if (text.size() < 2 || text.substr(text.size() - 2) != L"\r\n") text += L"\r\n";
    SendMessageW(h, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
}

HWND make(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id, DWORD ex = 0) {
    HWND hw = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(w), px(h), gWnd,
                              reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    SendMessageW(hw, WM_SETFONT, reinterpret_cast<WPARAM>(gFont), TRUE);
    return hw;
}

void comboAdd(int id, const wchar_t* text) { SendMessageW(item(id), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text)); }
int comboSel(int id) { return static_cast<int>(SendMessageW(item(id), CB_GETCURSEL, 0, 0)); }

std::wstring outputExtension() {
    switch (comboSel(IDC_FORMAT)) {
        case 1: return L".mmd";
        case 2: return L".json";
        default: return L".drawio";
    }
}

void suggestOutput(const std::wstring& input) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path p(input);
    fs::path out;
    if (fs::is_directory(p, ec)) {
        fs::path canon = fs::weakly_canonical(p, ec);
        std::wstring name = canon.filename().wstring();
        if (name.empty()) name = L"diagram";
        out = canon / (name + outputExtension());
    } else {
        out = p.parent_path() / (p.stem().wstring() + outputExtension());
    }
    setText(IDC_OUTPUT, out.wstring());
}

bool pickPath(bool folder, bool save, std::wstring& result) {
    IFileDialog* dlg = nullptr;
    HRESULT hr = CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                  save ? IID_IFileSaveDialog : IID_IFileOpenDialog, reinterpret_cast<void**>(&dlg));
    if (FAILED(hr) || !dlg) return false;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    if (folder) {
        dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        dlg->SetTitle(S->pickFolder);
    } else if (save) {
        COMDLG_FILTERSPEC spec[] = {{L"draw.io", L"*.drawio"}, {L"Mermaid", L"*.mmd"}, {L"JSON", L"*.json"}};
        dlg->SetFileTypes(3, spec);
        dlg->SetFileTypeIndex(static_cast<UINT>(comboSel(IDC_FORMAT) + 1));
        dlg->SetDefaultExtension(outputExtension().c_str() + 1);
        dlg->SetOptions(opts | FOS_OVERWRITEPROMPT | FOS_FORCEFILESYSTEM);
        std::wstring cur = getText(IDC_OUTPUT);
        if (!cur.empty()) {
            std::filesystem::path p(cur);
            dlg->SetFileName(p.filename().wstring().c_str());
        }
    } else {
        COMDLG_FILTERSPEC spec[] = {{S->pickFile, L"*.sql;*.py;*.hql"}, {L"*.*", L"*.*"}};
        dlg->SetFileTypes(2, spec);
        dlg->SetOptions(opts | FOS_FORCEFILESYSTEM);
    }
    bool ok = false;
    if (SUCCEEDED(dlg->Show(gWnd))) {
        IShellItem* si = nullptr;
        if (SUCCEEDED(dlg->GetResult(&si)) && si) {
            PWSTR path = nullptr;
            if (SUCCEEDED(si->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                result = path;
                CoTaskMemFree(path);
                ok = true;
            }
            si->Release();
        }
    }
    dlg->Release();
    return ok;
}

void setInput(const std::wstring& path) {
    gExtraInputs.clear();
    setText(IDC_INPUT, path);
    suggestOutput(path);
}

void runGeneration() {
    std::wstring input = getText(IDC_INPUT);
    std::wstring output = getText(IDC_OUTPUT);
    if (input.empty()) {
        MessageBoxW(gWnd, S->noInput, S->title, MB_ICONINFORMATION);
        return;
    }
    if (output.empty()) {
        MessageBoxW(gWnd, S->noOutput, S->title, MB_ICONINFORMATION);
        return;
    }
    d2d::Options opt;
    opt.inputs.push_back(narrow(input));
    for (auto& extra : gExtraInputs) opt.inputs.push_back(narrow(extra));
    opt.output = narrow(output);
    opt.sql = checked(IDC_SQL);
    opt.python = checked(IDC_PY);
    opt.split = checked(IDC_SPLIT);
    opt.taskSql = checked(IDC_TASKSQL);
    opt.legend = checked(IDC_LEGEND);
    opt.leftToRight = comboSel(IDC_DIRECTION) != 1;
    int g = comboSel(IDC_GROUP);
    opt.sqlGroup = g == 1 ? "file" : (g == 2 ? "none" : "schema");
    int f = comboSel(IDC_FORMAT);
    opt.format = f == 1 ? "mermaid" : (f == 2 ? "json" : "drawio");
    if (!opt.sql && !opt.python) {
        opt.sql = opt.python = true;
        setChecked(IDC_SQL, true);
        setChecked(IDC_PY, true);
    }

    setText(IDC_LOG, L"");
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    EnableWindow(item(IDC_RUN), FALSE);
    d2d::RunStats stats;
    std::string error;
    bool ok = d2d::run(opt, stats, error, [](const std::string& msg) { appendLog(widen(msg)); });
    EnableWindow(item(IDC_RUN), TRUE);
    SetCursor(old);
    if (!ok) {
        appendLog(std::wstring(S->failed) + L": " + widen(error));
        EnableWindow(item(IDC_OPEN), FALSE);
        EnableWindow(item(IDC_FOLDER), FALSE);
        MessageBeep(MB_ICONERROR);
        return;
    }
    appendLog(L"SQL: " + std::to_wstring(stats.sqlFiles) + L", Python: " + std::to_wstring(stats.pyFiles));
    appendLog(L"DAGs: " + std::to_wstring(stats.dags) + L", tasks: " + std::to_wstring(stats.tasks) +
              L", tables: " + std::to_wstring(stats.tables) + L", links: " + std::to_wstring(stats.edges) +
              L", pages: " + std::to_wstring(stats.pages));
    appendLog(std::wstring(S->done) + L": " + output);
    gLastOutput = output;
    EnableWindow(item(IDC_OPEN), TRUE);
    EnableWindow(item(IDC_FOLDER), TRUE);
}

void createControls() {
    const int W = 620;
    int y = 12;
    make(L"STATIC", S->input, 0, 12, y, W - 24, 18, IDC_LABEL);
    y += 20;
    make(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, 12, y, W - 24 - 200, 24, IDC_INPUT, WS_EX_CLIENTEDGE);
    make(L"BUTTON", S->folder, BS_PUSHBUTTON | WS_TABSTOP, W - 12 - 192, y - 1, 94, 26, IDC_BROWSE_DIR);
    make(L"BUTTON", S->file, BS_PUSHBUTTON | WS_TABSTOP, W - 12 - 94, y - 1, 94, 26, IDC_BROWSE_FILE);
    y += 34;
    make(L"STATIC", S->output, 0, 12, y, W - 24, 18, IDC_LABEL);
    y += 20;
    make(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, 12, y, W - 24 - 200, 24, IDC_OUTPUT, WS_EX_CLIENTEDGE);
    make(L"BUTTON", S->saveAs, BS_PUSHBUTTON | WS_TABSTOP, W - 12 - 192, y - 1, 192, 26, IDC_BROWSE_OUT);
    y += 38;

    make(L"BUTTON", S->sql, BS_AUTOCHECKBOX | WS_TABSTOP, 12, y, 290, 20, IDC_SQL);
    make(L"BUTTON", S->split, BS_AUTOCHECKBOX | WS_TABSTOP, 310, y, 300, 20, IDC_SPLIT);
    y += 24;
    make(L"BUTTON", S->python, BS_AUTOCHECKBOX | WS_TABSTOP, 12, y, 290, 20, IDC_PY);
    make(L"BUTTON", S->taskSql, BS_AUTOCHECKBOX | WS_TABSTOP, 310, y, 300, 20, IDC_TASKSQL);
    y += 24;
    make(L"BUTTON", S->legend, BS_AUTOCHECKBOX | WS_TABSTOP, 12, y, 290, 20, IDC_LEGEND);
    y += 32;

    make(L"STATIC", S->direction, 0, 12, y + 4, 110, 20, IDC_LABEL);
    make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 124, y, 170, 200, IDC_DIRECTION);
    make(L"STATIC", S->group, 0, 310, y + 4, 150, 20, IDC_LABEL);
    make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 460, y, 148, 200, IDC_GROUP);
    y += 32;
    make(L"STATIC", S->format, 0, 12, y + 4, 110, 20, IDC_LABEL);
    make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 124, y, 170, 200, IDC_FORMAT);
    y += 40;

    make(L"BUTTON", S->run, BS_DEFPUSHBUTTON | WS_TABSTOP, 12, y, 200, 34, IDC_RUN);
    make(L"BUTTON", S->open, BS_PUSHBUTTON | WS_TABSTOP | WS_DISABLED, 222, y, 190, 34, IDC_OPEN);
    make(L"BUTTON", S->openFolder, BS_PUSHBUTTON | WS_TABSTOP | WS_DISABLED, 422, y, 186, 34, IDC_FOLDER);
    y += 44;
    make(L"EDIT", L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, 12, y, W - 24, 150, IDC_LOG,
         WS_EX_CLIENTEDGE);

    comboAdd(IDC_DIRECTION, S->lr);
    comboAdd(IDC_DIRECTION, S->tb);
    SendMessageW(item(IDC_DIRECTION), CB_SETCURSEL, 0, 0);
    comboAdd(IDC_GROUP, S->bySchema);
    comboAdd(IDC_GROUP, S->byFile);
    comboAdd(IDC_GROUP, S->noGroup);
    SendMessageW(item(IDC_GROUP), CB_SETCURSEL, 0, 0);
    comboAdd(IDC_FORMAT, L"draw.io (.drawio)");
    comboAdd(IDC_FORMAT, L"Mermaid (.mmd)");
    comboAdd(IDC_FORMAT, L"JSON (.json)");
    SendMessageW(item(IDC_FORMAT), CB_SETCURSEL, 0, 0);
    setChecked(IDC_SQL, true);
    setChecked(IDC_PY, true);
    setChecked(IDC_TASKSQL, true);
    setChecked(IDC_LEGEND, true);
    setText(IDC_LOG, S->hint);
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            gWnd = hwnd;
            createControls();
            DragAcceptFiles(hwnd, TRUE);
            return 0;
        case WM_DROPFILES: {
            HDROP drop = reinterpret_cast<HDROP>(wp);
            UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
            std::vector<std::wstring> paths;
            for (UINT i = 0; i < count; ++i) {
                UINT len = DragQueryFileW(drop, i, nullptr, 0);
                std::wstring p(len + 1, L'\0');
                DragQueryFileW(drop, i, &p[0], len + 1);
                p.resize(len);
                paths.push_back(p);
            }
            DragFinish(drop);
            if (!paths.empty()) {
                setInput(paths[0]);
                gExtraInputs.assign(paths.begin() + 1, paths.end());
                if (!gExtraInputs.empty()) {
                    appendLog(L"+ " + std::to_wstring(gExtraInputs.size()) + L" more");
                }
            }
            return 0;
        }
        case WM_COMMAND: {
            int id = LOWORD(wp);
            std::wstring path;
            switch (id) {
                case IDC_BROWSE_DIR:
                    if (pickPath(true, false, path)) setInput(path);
                    break;
                case IDC_BROWSE_FILE:
                    if (pickPath(false, false, path)) setInput(path);
                    break;
                case IDC_BROWSE_OUT:
                    if (pickPath(false, true, path)) setText(IDC_OUTPUT, path);
                    break;
                case IDC_FORMAT:
                    if (HIWORD(wp) == CBN_SELCHANGE) {
                        std::wstring out = getText(IDC_OUTPUT);
                        if (!out.empty()) {
                            std::filesystem::path p(out);
                            p.replace_extension(outputExtension());
                            setText(IDC_OUTPUT, p.wstring());
                        }
                    }
                    break;
                case IDC_RUN: runGeneration(); break;
                case IDC_OPEN:
                    if (!gLastOutput.empty()) {
                        auto r = reinterpret_cast<INT_PTR>(
                            ShellExecuteW(hwnd, L"open", gLastOutput.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
                        if (r <= 32) MessageBoxW(hwnd, S->cannotOpen, S->title, MB_ICONINFORMATION);
                    }
                    break;
                case IDC_FOLDER:
                    if (!gLastOutput.empty()) {
                        std::wstring args = L"/select,\"" + gLastOutput + L"\"";
                        ShellExecuteW(hwnd, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
                    }
                    break;
                default: break;
            }
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wp);
            if (reinterpret_cast<HWND>(lp) == item(IDC_LOG)) {
                SetBkColor(dc, GetSysColor(COLOR_WINDOW));
                return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
            }
            SetBkMode(dc, TRANSPARENT);
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    if (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN) S = &kRu;

    HDC screen = GetDC(nullptr);
    gDpi = GetDeviceCaps(screen, LOGPIXELSY);
    ReleaseDC(nullptr, screen);

    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    gFont = CreateFontIndirectW(&ncm.lfMessageFont);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    wc.lpszClassName = L"dag2drawio";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    RECT rc{0, 0, px(620), px(512)};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&rc, style, FALSE);
    std::wstring title = std::wstring(L"dag2drawio ") + widen(d2d::kVersion);
    HWND hwnd = CreateWindowExW(WS_EX_ACCEPTFILES, wc.lpszClassName, title.c_str(), style, CW_USEDEFAULT, CW_USEDEFAULT,
                                rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, inst, nullptr);
    if (!hwnd) return 1;

    // A path on the command line (Explorer "Send to", context menu, drag onto the .exe).
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        if (argc > 1) {
            setInput(argv[1]);
            for (int i = 2; i < argc; ++i) gExtraInputs.emplace_back(argv[i]);
        }
        LocalFree(argv);
    }

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    DeleteObject(gFont);
    CoUninitialize();
    return 0;
}
