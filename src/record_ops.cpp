// Добавление, изменение, удаление и поиск работают с файлом напрямую:
// записи читаются по одной, без загрузки в массив.
#include "record_ops.h"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#include "achievement.h"
#include "app_config.h"
#include "console_io.h"
#include "errors.h"
#include "record_file.h"

namespace ops {

static void printNotReady(const std::string& operationName) {
    std::cout << "Функция «" << operationName << "» находится в разработке.\n";
}

// Вывод всех не удалённых записей файла таблицей.
static void showFile(const std::string& path, FileKind kind) {
    RecordFile file(path, kind, RecordFile::Mode::ReadOnly);
    std::cout << "\n" << fileKindName(kind) << " («" << path << "»)\n";
    std::size_t shownCount = 0;
    for (std::size_t position = 0; position < file.recordCount(); ++position) {
        const Achievement record = file.read(position);
        if (record.isDeleted) {
            continue;
        }
        if (shownCount == 0) {
            printTableHeader();
        }
        printTableRow(record);
        ++shownCount;
    }
    if (shownCount == 0) {
        std::cout << "Файл не содержит записей.\n";
    } else {
        con::printRule(100);
        std::cout << "Всего записей: " << shownCount << "\n";
    }
}

// Вывод одной записи с заголовком таблицы.
static void showRecord(const Achievement& record) {
    printTableHeader();
    printTableRow(record);
    con::printRule(100);
}

// Количество не удалённых записей в файле.
static std::size_t countActiveRecords(RecordFile& file) {
    std::size_t activeCount = 0;
    for (std::size_t position = 0; position < file.recordCount(); ++position) {
        if (!file.read(position).isDeleted) {
            ++activeCount;
        }
    }
    return activeCount;
}

// Последовательный поиск записи по регистрационному номеру.
// true — запись найдена, её позиция в файле записывается в foundPosition.
static bool findPositionById(RecordFile& file, std::uint32_t id, std::size_t& foundPosition) {
    for (std::size_t position = 0; position < file.recordCount(); ++position) {
        const Achievement record = file.read(position);
        if (!record.isDeleted && record.id == id) {
            foundPosition = position;
            return true;
        }
    }
    return false;
}

// Запрашивает регистрационный номер, пока не будет введён существующий.
// Регистрационный номер уникален, поэтому запись выбирается однозначно.
static std::size_t chooseRecord(RecordFile& file, const std::string& prompt) {
    while (true) {
        const int id = con::readInt(prompt, 0, 999999999,
                                    "Ошибка: введите регистрационный номер (целое число).");
        if (id == 0) {
            throw OperationCancelled();
        }
        std::size_t position = 0;
        if (findPositionById(file, static_cast<std::uint32_t>(id), position)) {
            return position;
        }
        std::cout << "Запись с регистрационным номером " << id
                  << " не найдена. Повторите ввод или введите 0 для отмены.\n";
    }
}

// Дата в виде числа ГГГГММДД — так даты удобно сравнивать.
static int dateToNumber(const Date& date) {
    return date.year * 10000 + date.month * 100 + date.day;
}

// Ввод даты с проверкой. «0» отменяет операцию.
static Date readDate(const std::string& prompt) {
    while (true) {
        const std::string text = con::readLine(prompt);
        if (con::isCancel(text)) {
            throw OperationCancelled();
        }
        Date date{};
        const std::string error = checkDate(text, date);
        if (error.empty()) {
            return date;
        }
        std::cout << "Ошибка: " << error << ".\n";
    }
}

// Создание исходного файла

void createSourceFile() {
    ensureDataDirectory();

    if (fileExists(cfg::SOURCE_FILE)) {
        std::cout << "Исходный файл уже существует.\n";
        if (!con::confirm("Создать новый файл? Все прежние записи будут потеряны")) {
            throw OperationCancelled();
        }
    }

    // Записи пишутся во временный файл. Он заменяет исходный только после
    // подтверждения, поэтому при отмене старый файл не меняется.
    const std::string temporaryPath = cfg::SOURCE_FILE + ".tmp";
    writeHeaderOnlyFile(temporaryPath, FileKind::Source);
    std::size_t enteredCount = 0;
    {
        RecordFile newFile(temporaryPath, FileKind::Source, RecordFile::Mode::ReadWrite);
        while (true) {
            std::cout << "\n--- Запись " << enteredCount + 1 << " ---\n";
            try {
                Achievement record = inputAchievement();
                record.id = newFile.takeNextId();
                newFile.append(record);
                ++enteredCount;
                std::cout << "Запись принята, регистрационный номер: " << record.id << ".\n";
            } catch (const OperationCancelled&) {
                std::cout << "Ввод текущей записи прерван.\n";
                break;
            }
            if (!con::confirm("Ввести ещё одну запись?")) {
                break;
            }
        }
    }

    bool shouldSave = false;
    if (enteredCount == 0) {
        shouldSave = con::confirm("Записи не введены. Создать пустой исходный файл?");
    } else {
        shouldSave = con::confirm("Сохранить исходный файл (записей: " +
                                  std::to_string(enteredCount) + ")?");
    }
    if (!shouldSave) {
        removeFileQuietly(temporaryPath);
        throw OperationCancelled();
    }
    replaceFile(temporaryPath, cfg::SOURCE_FILE);
    std::cout << "Исходный файл «" << cfg::SOURCE_FILE << "» создан. Записей: " << enteredCount
              << ".\n";
}

// Просмотр

void viewSourceFile() {
    showFile(cfg::SOURCE_FILE, FileKind::Source);
}

// Добавление

void addRecord() {
    std::uint32_t newId = 0;
    {
        RecordFile file(cfg::SOURCE_FILE, FileKind::Source, RecordFile::Mode::ReadWrite);
        Achievement record = inputAchievement();
        std::cout << "\nПроверьте введённые данные:\n";
        printTableRow(record);
        if (!con::confirm("Сохранить запись?")) {
            throw OperationCancelled();
        }
        newId = file.takeNextId();
        record.id = newId;
        file.append(record);  // дописываем в конец, остальные записи не трогаем
    }
    std::cout << "Запись добавлена. Регистрационный номер: " << newId << ".\n";
    if (con::confirm("Показать содержимое исходного файла?")) {
        viewSourceFile();
    }
}

// Изменение

void editRecord() {
    std::uint32_t editedId = 0;
    bool isSignatureReset = false;
    {
        RecordFile file(cfg::SOURCE_FILE, FileKind::Source, RecordFile::Mode::ReadWrite);
        if (countActiveRecords(file) == 0) {
            std::cout << "Файл не содержит записей.\n";
            return;
        }
        const std::size_t position =
            chooseRecord(file, "Регистрационный номер записи (0 — отмена): ");
        Achievement record = file.read(position);
        showRecord(record);

        std::cout << "Поля записи:\n";
        for (int fieldNumber = 1; fieldNumber <= FIELD_COUNT; ++fieldNumber) {
            std::cout << " " << fieldNumber << " — " << fieldName(static_cast<Field>(fieldNumber))
                      << "\n";
        }
        const int fieldNumber =
            con::readInt("Номер поля для изменения (0 — отмена): ", 0, FIELD_COUNT);
        if (fieldNumber == 0) {
            throw OperationCancelled();
        }
        inputField(record, static_cast<Field>(fieldNumber));

        // Старая подпись относится к прежним данным, после изменения она недействительна.
        if (record.isSigned) {
            record.isSigned = 0;
            record.signature = 0;
            isSignatureReset = true;
        }

        std::cout << "\nЗапись после изменения:\n";
        showRecord(record);
        if (!con::confirm("Изменить запись?")) {
            throw OperationCancelled();
        }
        file.write(position, record);  // перезапись на том же месте, остальные записи не трогаем
        editedId = record.id;
    }
    std::cout << "Запись №" << editedId << " изменена.";
    if (isSignatureReset) {
        std::cout << " Подпись записи сброшена.";
    }
    std::cout << "\n";
    if (con::confirm("Показать содержимое исходного файла?")) {
        viewSourceFile();
    }
}

// Удаление

void deleteRecord() {
    std::uint32_t deletedId = 0;
    {
        RecordFile file(cfg::SOURCE_FILE, FileKind::Source, RecordFile::Mode::ReadWrite);
        if (countActiveRecords(file) == 0) {
            std::cout << "Файл не содержит записей.\n";
            return;
        }
        const std::size_t position =
            chooseRecord(file, "Регистрационный номер записи (0 — отмена): ");
        Achievement record = file.read(position);
        showRecord(record);
        if (!con::confirm("Удалить запись?")) {
            throw OperationCancelled();
        }
        // Удаление логическое: запись остаётся в файле, но получает признак удаления
        // и больше не показывается при просмотре, поиске, сортировке и фильтрации.
        record.isDeleted = 1;
        file.write(position, record);
        deletedId = record.id;
    }
    std::cout << "Запись №" << deletedId << " удалена.\n";
    if (con::confirm("Показать содержимое исходного файла?")) {
        viewSourceFile();
    }
}

// Поиск

void searchByStudentId() {
    RecordFile file(cfg::SOURCE_FILE, FileKind::Source, RecordFile::Mode::ReadOnly);

    std::string searchKey;
    while (true) {
        searchKey = con::readLine("Номер зачётной книжки для поиска (6–10 цифр, 0 — отмена): ");
        if (con::isCancel(searchKey)) {
            throw OperationCancelled();
        }
        const std::string error = checkStudentId(searchKey);
        if (error.empty()) {
            break;
        }
        std::cout << "Ошибка: " << error << ".\n";
    }

    // Ключи сравниваются на точное совпадение строки.
    // Файл просматривается последовательно, без загрузки в массив.
    std::size_t foundCount = 0;
    for (std::size_t position = 0; position < file.recordCount(); ++position) {
        const Achievement record = file.read(position);
        if (record.isDeleted) {
            continue;
        }
        if (getText(record.studentId, STUDENT_ID_SIZE) == searchKey) {
            if (foundCount == 0) {
                printTableHeader();
            }
            printTableRow(record);
            ++foundCount;
        }
    }
    if (foundCount == 0) {
        std::cout << "Записи с номером зачётной книжки «" << searchKey << "» не найдены.\n";
    } else {
        con::printRule(100);
        std::cout << "Найдено записей: " << foundCount << "\n";
    }
}

// Сортировка

// Сравнение двух записей по выбранному полю.
// Результат меньше нуля — первая запись раньше, больше нуля — позже, ноль — равны.
static int compareByField(const Achievement& first, const Achievement& second, int sortField) {
    switch (sortField) {
        case 1:
            return getText(first.fullName, FULL_NAME_SIZE)
                .compare(getText(second.fullName, FULL_NAME_SIZE));
        case 2:
            return getText(first.group, GROUP_SIZE).compare(getText(second.group, GROUP_SIZE));
        case 3:
            return dateToNumber(first.date) - dateToNumber(second.date);
        case 4:
            return first.points - second.points;
        case 5:
            return first.level - second.level;
    }
    return 0;
}

void sortRecords() {
    // Для сортировки записи загружаются в контейнер std::vector.
    // Исходный файл при этом не изменяется.
    std::vector<Achievement> records;
    {
        RecordFile file(cfg::SOURCE_FILE, FileKind::Source, RecordFile::Mode::ReadOnly);
        for (std::size_t position = 0; position < file.recordCount(); ++position) {
            const Achievement record = file.read(position);
            if (!record.isDeleted) {
                records.push_back(record);
            }
        }
    }
    if (records.empty()) {
        std::cout << "Файл не содержит записей.\n";
        return;
    }

    std::cout << "Поле сортировки: 1 — ФИО, 2 — группа, 3 — дата, 4 — баллы, 5 — уровень\n";
    const int sortField = con::readInt("Поле (0 — отмена): ", 0, 5);
    if (sortField == 0) {
        throw OperationCancelled();
    }
    std::cout << "Направление: 1 — по возрастанию, 2 — по убыванию\n";
    const int direction = con::readInt("Направление (0 — отмена): ", 0, 2);
    if (direction == 0) {
        throw OperationCancelled();
    }
    const bool isDescending = (direction == 2);

    // stable_sort сохраняет прежний порядок записей с одинаковым значением поля.
    std::stable_sort(records.begin(), records.end(),
                     [sortField, isDescending](const Achievement& first, const Achievement& second) {
                         const int result = compareByField(first, second, sortField);
                         return isDescending ? result > 0 : result < 0;
                     });

    printTableHeader();
    for (const Achievement& record : records) {
        printTableRow(record);
    }
    con::printRule(100);
    std::cout << "Отсортировано записей: " << records.size() << ". Исходный файл не изменён.\n";
}

// Фильтрация

// Условие фильтрации, выбранное пользователем.
struct FilterCondition {
    int type;       // 1 — категория, 2 — уровень, 3 — баллы, 4 — период, 5 — подписанные
    int value;      // категория, минимальный уровень или минимальные баллы
    int dateFrom;   // начало периода в виде ГГГГММДД
    int dateTo;     // конец периода в виде ГГГГММДД
};

static int readConditionValue(const std::string& prompt, int maxValue) {
    const int value = con::readInt(prompt, 0, maxValue);
    if (value == 0) {
        throw OperationCancelled();
    }
    return value;
}

static FilterCondition inputFilterCondition() {
    std::cout << "Условие: 1 — категория, 2 — уровень не ниже, 3 — баллы не меньше, "
                 "4 — период дат, 5 — только подписанные\n";
    FilterCondition condition{};
    condition.type = con::readInt("Условие (0 — отмена): ", 0, 5);
    if (condition.type == 0) {
        throw OperationCancelled();
    }

    if (condition.type == 1) {
        for (int category = 1; category <= CATEGORY_COUNT; ++category) {
            std::cout << category << " — " << categoryName(category)
                      << (category < CATEGORY_COUNT ? "; " : "\n");
        }
        condition.value = readConditionValue("Категория (1–5, 0 — отмена): ", CATEGORY_COUNT);
    } else if (condition.type == 2) {
        for (int level = 1; level <= LEVEL_COUNT; ++level) {
            std::cout << level << " — " << levelName(level) << (level < LEVEL_COUNT ? "; " : "\n");
        }
        condition.value = readConditionValue("Уровень не ниже (1–5, 0 — отмена): ", LEVEL_COUNT);
    } else if (condition.type == 3) {
        condition.value = readConditionValue("Баллы не меньше (1–100, 0 — отмена): ", MAX_POINTS);
    } else if (condition.type == 4) {
        condition.dateFrom = dateToNumber(readDate("Начало периода (ДД.ММ.ГГГГ, 0 — отмена): "));
        while (true) {
            condition.dateTo = dateToNumber(readDate("Конец периода (ДД.ММ.ГГГГ, 0 — отмена): "));
            if (condition.dateTo >= condition.dateFrom) {
                break;
            }
            std::cout << "Ошибка: конец периода не может быть раньше начала. Повторите ввод.\n";
        }
    }
    return condition;
}

static bool matchesCondition(const Achievement& record, const FilterCondition& condition) {
    switch (condition.type) {
        case 1:
            return record.category == condition.value;
        case 2:
            return record.level >= condition.value;
        case 3:
            return record.points >= condition.value;
        case 4: {
            const int recordDate = dateToNumber(record.date);
            return recordDate >= condition.dateFrom && recordDate <= condition.dateTo;
        }
        case 5:
            return record.isSigned == 1;
    }
    return false;
}

void filterRecords() {
    RecordFile file(cfg::SOURCE_FILE, FileKind::Source, RecordFile::Mode::ReadOnly);
    if (countActiveRecords(file) == 0) {
        std::cout << "Файл не содержит записей.\n";
        return;
    }
    const FilterCondition condition = inputFilterCondition();

    // Файл просматривается последовательно, подходящие записи сразу выводятся.
    std::size_t selectedCount = 0;
    for (std::size_t position = 0; position < file.recordCount(); ++position) {
        const Achievement record = file.read(position);
        if (record.isDeleted || !matchesCondition(record, condition)) {
            continue;
        }
        if (selectedCount == 0) {
            printTableHeader();
        }
        printTableRow(record);
        ++selectedCount;
    }
    if (selectedCount == 0) {
        std::cout << "Нет записей, удовлетворяющих условию.\n";
    } else {
        con::printRule(100);
        std::cout << "Отобрано записей: " << selectedCount << "\n";
    }
}

// В разработке

void buildVerifiedFile() {
    printNotReady("Сформировать файл подтверждённых достижений");
}

void viewVerifiedFile() {
    printNotReady("Просмотреть файл подтверждённых достижений");
}

void showActivityRating() {
    printNotReady("Рейтинг активности");
}

}
