#include "app_menu.h"

#include <iostream>
#include <string>
#include <vector>

#include "app_config.h"
#include "console_io.h"
#include "errors.h"
#include "record_ops.h"
#include "signature.h"

// Пункт меню: номер команды, название и функция, которая её выполняет.
struct MenuItem {
    int command;
    std::string title;
    void (*action)();
};

void printBanner() {
    con::printRule(72, '=');
    std::cout << cfg::PROGRAM_CODE << std::endl << cfg::PROGRAM_NAME_FIRST_LINE << std::endl
              << cfg::PROGRAM_NAME_SECOND_LINE << std::endl
              << "Версия " << cfg::PROGRAM_VERSION << std::endl;
    con::printRule(72, '=');
}

// Выполняет операцию. Любая ожидаемая ошибка выводится, после чего
// пользователь возвращается в меню.
static void runAction(const MenuItem& item) {
    try {
        item.action();
    } catch (const OperationCancelled&) {
        std::cout << "Операция отменена. Данные не изменены." << std::endl;
    } catch (const InputClosed&) {
        throw;
    } catch (const AppError& error) {
        std::cout << "Ошибка: операция «" << item.title << "» не выполнена." << std::endl
                  << "Причина: " << error.what() << "." << std::endl;
    }
}


// Предупреждение перед заменой ключей
static void warnBeforeReplacingKeys() {
    if (!sig::keysExist()) {
        return;
    }
    std::cout << "Внимание: ключи уже созданы. После замены ключей ранее подписанные" << std::endl
              << "записи не пройдут проверку, их нужно будет подписать заново." << std::endl;
    if (!con::confirm("Заменить ключи?")) {
        throw OperationCancelled();
    }
}

static void generateKeysDialog() {
    warnBeforeReplacingKeys();
    const RsaKeys keys = sig::generateKeys();
    sig::saveKeys(keys);
    std::cout << "Ключи созданы и сохранены в «" << cfg::KEYS_FILE << "»." << std::endl
              << "Открытый ключ: n = " << keys.modulus << ", e = " << keys.publicExponent
              << std::endl;
}

// Учебный режим: ключи из заданных p, q и e для ручного расчёта.
static void manualKeysDialog() {
    std::cout << "Учебный режим: ключи строятся из заданных простых чисел p и q." << std::endl
              << "Нужен для ручного расчёта в контрольном примере (например, p = 61," << std::endl
              << "q = 53, e = 17). Для отмены введите 0." << std::endl;
    const int maxValue = static_cast<int>(MAX_MODULUS);
    const int firstPrime = con::readInt("p (простое число): ", 0, maxValue);
    if (firstPrime == 0) {
        throw OperationCancelled();
    }
    const int secondPrime = con::readInt("q (простое число, не равное p): ", 0, maxValue);
    if (secondPrime == 0) {
        throw OperationCancelled();
    }
    const int publicExponent = con::readInt("e (взаимно простое с (p-1)(q-1)): ", 0, maxValue);
    if (publicExponent == 0) {
        throw OperationCancelled();
    }

    const RsaKeys keys = sig::makeKeys(static_cast<std::uint32_t>(firstPrime),
                                       static_cast<std::uint32_t>(secondPrime),
                                       static_cast<std::uint32_t>(publicExponent));
    const int eulerPhi = (firstPrime - 1) * (secondPrime - 1);
    std::cout << "n = p * q = " << firstPrime << " * " << secondPrime << " = " << keys.modulus
              << std::endl
              << "ф(n) = (p - 1) * (q - 1) = " << eulerPhi << std::endl
              << "d = e^(-1) mod ф(n) = " << keys.privateExponent << std::endl;
    warnBeforeReplacingKeys();
    sig::saveKeys(keys);
    std::cout << "Учебные ключи сохранены в «" << cfg::KEYS_FILE << "»." << std::endl;
}

static void showKeysDialog() {
    const RsaKeys keys = sig::loadKeys();
    std::cout << "Тип ключей: "
              << (keys.isEducational ? "учебные (заданы вручную)" : "сгенерированы")
              << std::endl
              << "Открытый ключ: n = " << keys.modulus << ", e = " << keys.publicExponent
              << std::endl;
}

static void signatureMenu() {
    const std::vector<MenuItem> items = {
        {1, "Сгенерировать ключи", generateKeysDialog},
        {2, "Задать ключи вручную (учебный режим)", manualKeysDialog},
        {3, "Показать открытый ключ", showKeysDialog},
        {4, "Подписать запись", ops::signRecord},
        {5, "Проверить подпись записи", ops::verifyRecord},
    };
    const int maxCommand = 5;

    while (true) {
        std::cout << std::endl << "===== Электронная подпись =====" << std::endl;
        for (const MenuItem& item : items) {
            std::cout << " " << item.command << " — " << item.title << std::endl;
        }
        std::cout << " 0 — Назад в главное меню" << std::endl;

        const int command = con::readInt("Введите номер команды: ", 0, maxCommand,
                                         "Ошибка: неизвестная команда. Введите номер от 0 до 5.");
        if (command == 0) {
            return;
        }
        runAction(items[command - 1]);
    }
}

void runMainMenu() {
    const std::vector<MenuItem> items = {
        {1, "Создать исходный файл", ops::createSourceFile},
        {2, "Просмотреть исходный файл", ops::viewSourceFile},
        {3, "Добавить запись", ops::addRecord},
        {4, "Изменить запись", ops::editRecord},
        {5, "Удалить запись", ops::deleteRecord},
        {6, "Поиск по номеру зачётной книжки", ops::searchByStudentId},
        {7, "Сортировка записей", ops::sortRecords},
        {8, "Фильтрация записей", ops::filterRecords},
        {9, "Сформировать файл подтверждённых достижений", ops::buildVerifiedFile},
        {10, "Просмотреть файл подтверждённых достижений", ops::viewVerifiedFile},
        {11, "Электронная подпись", signatureMenu},
        {12, "Рейтинг активности", ops::showActivityRating},
    };
    const int maxCommand = 12;

    while (true) {
        std::cout << std::endl << "===== Главное меню =====" << std::endl;
        for (const MenuItem& item : items) {
            std::cout << (item.command < 10 ? " " : "") << item.command << " — " << item.title
                      << std::endl;
        }
        std::cout << " 0 — Выход" << std::endl;

        const int command = con::readInt("Введите номер команды: ", 0, maxCommand,
                                         "Ошибка: неизвестная команда. Введите номер от 0 до 12.");
        if (command == 0) {
            break;
        }
        runAction(items[command - 1]);
    }
    std::cout << "Работа программы завершена." << std::endl;
}
