#pragma once

#include <stdexcept>
#include <string>

class AppError : public std::runtime_error {
public:
    explicit AppError(const std::string& message) : std::runtime_error(message) {}
};

// Файл не найден или нет доступа.
class FileOpenError : public AppError {
public:
    explicit FileOpenError(const std::string& message) : AppError(message) {}
};

// Ошибка при чтении файла.
class FileReadError : public AppError {
public:
    explicit FileReadError(const std::string& message) : AppError(message) {}
};

// Ошибка при записи в файл.
class FileWriteError : public AppError {
public:
    explicit FileWriteError(const std::string& message) : AppError(message) {}
};

// Файл не соответствует формату.
class FileFormatError : public AppError {
public:
    explicit FileFormatError(const std::string& message) : AppError(message) {}
};

// Пользователь отменил операцию (ввёл 0).
class OperationCancelled : public AppError {
public:
    OperationCancelled() : AppError("Операция отменена пользователем") {}
};

// Поток ввода закрыт (Ctrl+D / Ctrl+Z).
class InputClosed : public AppError {
public:
    InputClosed() : AppError("Поток ввода закрыт") {}
};

// Ошибка учётных данных. Текст не раскрывает хеш и служебные данные.
class AuthError : public AppError {
public:
    explicit AuthError(const std::string& message) : AppError(message) {}
};

// Ошибка электронной подписи: нет ключей, неверные параметры RSA.
class CryptoError : public AppError {
public:
    explicit CryptoError(const std::string& message) : AppError(message) {}
};
