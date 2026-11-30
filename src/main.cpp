#include <iostream>

#include "app_menu.h"
#include "auth.h"
#include "console_io.h"
#include "errors.h"
#include "record_file.h"

int main() {
    con::init();
    printBanner();

    try {
        ensureDataDirectory();

        // Первый запуск: учётных данных ещё нет — пользователь их задаёт.
        if (!auth::credentialsExist()) {
            auth::runFirstSetup();
        }

        if (!auth::runLogin()) {
            return 1;
        }
        runMainMenu();
    } catch (const InputClosed&) {
        std::cout << std::endl << "Ввод завершён. Работа программы прекращена." << std::endl;
    } catch (const AppError& error) {
        std::cout << "Ошибка: " << error.what() << "." << std::endl
                  << "Работа программы прекращена." << std::endl;
        return 1;
    } catch (const std::exception& error) {
        std::cout << "Непредвиденная ошибка: " << error.what() << std::endl;
        return 1;
    }
    return 0;
}
