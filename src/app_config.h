#pragma once

#include <string>

namespace cfg {

const std::string PROGRAM_NAME_FIRST_LINE =
    "Система учёта студенческой активности с использованием технологии";
const std::string PROGRAM_NAME_SECOND_LINE = "электронной подписи для верификации достижений";
const std::string PROGRAM_CODE = "СУСА-ЭП";
const std::string PROGRAM_VERSION = "0.4";

const std::string DATA_DIR = "data";
const std::string SOURCE_FILE = "data/achievements.dat";   // исходный файл
const std::string VERIFIED_FILE = "data/verified.dat";     // второй файл (позже)
const std::string AUTH_FILE = "data/auth.dat";             // логин и хеш пароля
const std::string KEYS_FILE = "data/keys.dat";             // ключи электронной подписи

const int MAX_LOGIN_ATTEMPTS = 3;

} 
