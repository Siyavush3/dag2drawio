// SPDX-License-Identifier: MIT
#include "i18n.hpp"

#include <QHash>
#include <QLocale>

namespace gui {

namespace {

Lang gLang = Lang::En;

const QHash<QString, QString>& russian() {
    static const QHash<QString, QString> t = [] {
        QHash<QString, QString> m;
        auto add = [&m](const char* en, const char* ru) { m.insert(QString::fromUtf8(en), QString::fromUtf8(ru)); };
        // Menus
        add("&File", "&Файл");
        add("&View", "&Вид");
        add("&Help", "&Справка");
        add("Exit", "Выход");
        add("Language", "Язык");
        add("Documentation", "Документация");
        add("Report a problem", "Сообщить о проблеме");
        add("About dag2drawio", "О программе dag2drawio");
        // Sources
        add("1. Sources", "1. Исходники");
        add("Drop folders or .sql / .py files here", "Перетащите сюда папки или файлы .sql / .py");
        add("Add folder...", "Добавить папку...");
        add("Add files...", "Добавить файлы...");
        add("Remove the selected items (Delete)", "Убрать выбранные (Delete)");
        add("Clear the list", "Очистить список");
        add("Folder with DAGs or SQL", "Папка с DAG или SQL");
        add("SQL or Python files", "Файлы SQL или Python");
        add("SQL and Python", "SQL и Python");
        add("All files", "Все файлы");
        // Mode
        add("2. What to document", "2. Что документировать");
        add("DAGs and SQL", "DAG и SQL");
        add("SQL only (table lineage)", "Только SQL (происхождение таблиц)");
        add("DAGs only (task structure)", "Только DAG (структура задач)");
        add("A page with DAGs and a page with the SQL data lineage. Tasks that run SQL are linked to tables.",
            "Страница с DAG и страница с происхождением данных SQL. Задачи, которые выполняют SQL, связаны с таблицами.");
        add("Which statements read and write which tables. SQL files and the SQL of DAG tasks; DAGs are not drawn.",
            "Какие запросы читают и пишут какие таблицы. Файлы SQL и SQL из задач DAG; сами DAG не рисуются.");
        add("Tasks, task groups, dependencies and links between DAGs. Tables are not drawn.",
            "Задачи, группы задач, зависимости и связи между DAG. Таблицы не рисуются.");
        add("Link tasks to the tables of their SQL", "Связывать задачи с таблицами их SQL");
        add("Include SQL from DAG tasks (sql=, query=)", "Брать SQL из задач DAG (sql=, query=)");
        add("Show the tables that tasks read and write", "Показывать таблицы, которые читают и пишут задачи");
        // Diagram options
        add("3. Diagram", "3. Схема");
        add("Direction", "Направление");
        add("Left to right", "Слева направо");
        add("Top to bottom", "Сверху вниз");
        add("Group tables", "Группировать таблицы");
        add("by schema", "по схемам БД");
        add("by file", "по файлам");
        add("no groups", "без групп");
        add("One page per DAG", "Отдельная страница на каждый DAG");
        add("Data flow page", "Страница «Потоки данных»");
        add("A first page where each DAG is one block between the tables, Kafka topics and S3 it reads and writes. Added when there are two or more DAGs.",
            "Первая страница, где каждый DAG — один блок между таблицами, топиками Kafka и S3, которые он читает и пишет. Появляется, если DAG два или больше.");
        add("Merge x_tmp, x_local into x", "Объединять x_tmp, x_local с таблицей x");
        add("Technical copies of a table (_tmp, _tmp_local, _local, _new, _old, _bak ...) are shown as the table itself.",
            "Технические копии таблицы (_tmp, _tmp_local, _local, _new, _old, _bak ...) показываются как сама таблица.");
        add("Legend", "Легенда");
        add("Statement types on SQL links", "Подписи INSERT / MERGE на связях SQL");
        add("Show SELECT queries that write nothing", "Показывать SELECT, которые ничего не пишут");
        add("Parse every .py file", "Разбирать все файлы .py");
        add("By default only files that mention airflow, prefect, dagster, DAG( or @task are parsed.",
            "По умолчанию разбираются только файлы, где есть airflow, prefect, dagster, DAG( или @task.");
        add("Skip", "Пропустить");
        add("for example: tests, *_old.sql", "например: tests, *_old.sql");
        add("Comma separated. A path is skipped if it contains the text or matches the * ? mask.",
            "Через запятую. Путь пропускается, если содержит текст или подходит под маску * ?.");
        // Output
        add("4. Result", "4. Результат");
        add("Format", "Формат");
        add("File for the diagram", "Файл для схемы");
        add("Choose where to save", "Выбрать, куда сохранить");
        add("Save the diagram as", "Сохранить схему как");
        add("Create diagram", "Создать схему");
        add("Working...", "Идёт работа...");
        // Preview
        add("Diagram", "Схема");
        add("Log", "Журнал");
        add("Page", "Страница");
        add("SQL lineage", "Происхождение данных SQL");
        add("Data flow", "Потоки данных");
        add("Zoom in", "Увеличить");
        add("Zoom out", "Уменьшить");
        add("Fit", "Целиком");
        add("Fit to window", "Вписать в окно");
        add("Find a task or table", "Найти задачу или таблицу");
        add("found", "найдено");
        add("not found", "не найдено");
        add("Save PNG...", "Сохранить PNG...");
        add("Show in folder", "Показать в папке");
        add("Open in draw.io", "Открыть в draw.io");
        add("Drop a folder with DAGs or SQL here", "Перетащите сюда папку с DAG или SQL");
        add("or add it with the buttons on the left, then press <b>Create diagram</b>.",
            "или добавьте её кнопками слева и нажмите <b>Создать схему</b>.");
        add("Nothing is executed and nothing is sent anywhere: the code is only read.",
            "Код не запускается и никуда не отправляется: он только читается.");
        add("Click a shape to see its details and links. Wheel: zoom, drag: move.",
            "Нажмите на фигуру, чтобы увидеть подробности и связи. Колесо мыши — масштаб, перетаскивание — сдвиг.");
        // Node details
        add("Task", "Задача");
        add("DAG / flow", "DAG / поток");
        add("Task group", "Группа задач");
        add("SQL file", "Файл SQL");
        add("Schema", "Схема БД");
        add("Table", "Таблица");
        add("View", "Представление");
        add("External object", "Внешний объект");
        add("Dataset", "Датасет");
        add("SELECT query", "Запрос SELECT");
        add("DAG (whole)", "DAG целиком");
        add("Kafka topic", "Топик Kafka");
        add("Object storage", "Объектное хранилище");
        add("External system", "Внешняя система");
        add("Role", "Роль");
        add("source (only read)", "источник (только чтение)");
        add("final (only written)", "итоговая (только запись)");
        add("intermediate", "промежуточная");
        add("Defined in", "Где описано");
        add("Upstream", "Входящие");
        add("Downstream", "Исходящие");
        // Status and messages
        add("Ready", "Готово к работе");
        add("Reading files...", "Чтение файлов...");
        add("Start:", "Запуск:");
        add("Written:", "Сохранено:");
        add("Error:", "Ошибка:");
        add("Image saved:", "Картинка сохранена:");
        add("DAGs", "DAG");
        add("tasks", "задач");
        add("tables", "таблиц");
        add("links", "связей");
        add("pages", "страниц");
        add("Add a folder or a file first.", "Сначала добавьте папку или файл.");
        add("Choose the output file.", "Выберите файл для результата.");
        add("Create the diagram first.", "Сначала создайте схему.");
        add("Cannot save the image.", "Не удалось сохранить картинку.");
        add("No program is set to open .drawio files. Install draw.io Desktop or open the file at app.diagrams.net. "
            "Open the draw.io web site?",
            "Нет программы для открытия файлов .drawio. Установите draw.io Desktop или откройте файл на "
            "app.diagrams.net. Открыть сайт draw.io?");
        add("Documents SQL and Python DAGs (Airflow, Prefect, Dagster, dbt) as draw.io diagrams.",
            "Документирует SQL и Python DAG (Airflow, Prefect, Dagster, dbt) в виде схем draw.io.");
        add("Works offline. Nothing is executed and nothing is sent anywhere.",
            "Работает без интернета. Код не запускается и никуда не отправляется.");
        // Core messages shown in the GUI
        add("no .sql or .py files found in the input", "в выбранных папках нет файлов .sql или .py");
        add("no .sql files found in the input", "в выбранных папках нет файлов .sql");
        add("no .py files found in the input", "в выбранных папках нет файлов .py");
        add("nothing to draw: no DAGs and no SQL data flow found", "нечего рисовать: не найдено ни DAG, ни потоков данных SQL");
        add("nothing to draw: no SQL that reads or writes tables was found",
            "нечего рисовать: не найден SQL, который читает или пишет таблицы");
        add("nothing to draw: no DAGs were found", "нечего рисовать: DAG не найдены");
        add("input not found", "не найдено");
        add("cannot open folder", "не удалось открыть папку");
        add("cannot write output file", "не удалось записать файл");
        return m;
    }();
    return t;
}

}  // namespace

void setLanguage(Lang lang) { gLang = lang; }
Lang language() { return gLang; }

Lang systemLanguage() {
    switch (QLocale::system().language()) {
        case QLocale::Russian:
        case QLocale::Belarusian:
        case QLocale::Ukrainian:
        case QLocale::Kazakh:
        case QLocale::Uzbek:
            return Lang::Ru;
        default:
            return Lang::En;
    }
}

QString L(const char* en) {
    QString key = QString::fromUtf8(en);
    if (gLang == Lang::Ru) {
        auto it = russian().constFind(key);
        if (it != russian().constEnd()) return it.value();
    }
    return key;
}

}  // namespace gui
