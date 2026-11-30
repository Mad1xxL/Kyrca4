#include "signature.h"

#include <cstring>
#include <fstream>
#include <random>
#include <string>

#include "app_config.h"
#include "errors.h"
#include "record_file.h"

namespace sig {

static const char KEY_SIGNATURE[4] = {'R', 'K', 'E', 'Y'};
static const std::uint32_t KEY_FORMAT_VERSION = 1;

// Математика

std::uint32_t multiplyModulo(std::uint32_t firstFactor, std::uint32_t secondFactor,
                             std::uint32_t modulus) {
    // Умножение через сложение и удвоение.
    // Все промежуточные значения меньше 2 * modulus < 2^31, поэтому
    // переполнения 32-битного числа не бывает.
    std::uint32_t result = 0;
    std::uint32_t addend = firstFactor % modulus;
    std::uint32_t multiplier = secondFactor;
    while (multiplier > 0) {
        if (multiplier % 2 == 1) {
            result = (result + addend) % modulus;
        }
        addend = (addend * 2) % modulus;
        multiplier = multiplier / 2;
    }
    return result;
}

std::uint32_t powerModulo(std::uint32_t base, std::uint32_t exponent, std::uint32_t modulus) {
    // Двоичное возведение в степень
    std::uint32_t result = 1 % modulus;
    std::uint32_t currentPower = base % modulus;
    std::uint32_t remainingExponent = exponent;
    while (remainingExponent > 0) {
        if (remainingExponent % 2 == 1) {
            result = multiplyModulo(result, currentPower, modulus);
        }
        currentPower = multiplyModulo(currentPower, currentPower, modulus);
        remainingExponent = remainingExponent / 2;
    }
    return result;
}

bool isPrime(std::uint32_t number) {
    if (number < 2) {
        return false;
    }
    if (number % 2 == 0) {
        return number == 2;
    }
    // Достаточно проверить нечётные делители до корня из number.
    for (std::uint32_t divisor = 3; divisor <= number / divisor; divisor += 2) {
        if (number % divisor == 0) {
            return false;
        }
    }
    return true;
}

std::uint32_t greatestCommonDivisor(std::uint32_t first, std::uint32_t second) {
    while (second != 0) {
        const std::uint32_t remainder = first % second;
        first = second;
        second = remainder;
    }
    return first;
}

std::uint32_t modularInverse(std::uint32_t value, std::uint32_t modulus) {
    // Расширенный алгоритм Евклида
    int previousRemainder = static_cast<int>(modulus);
    int currentRemainder = static_cast<int>(value % modulus);
    int previousCoefficient = 0;
    int currentCoefficient = 1;
    while (currentRemainder != 0) {
        const int quotient = previousRemainder / currentRemainder;

        const int nextRemainder = previousRemainder - quotient * currentRemainder;
        previousRemainder = currentRemainder;
        currentRemainder = nextRemainder;

        const int nextCoefficient = previousCoefficient - quotient * currentCoefficient;
        previousCoefficient = currentCoefficient;
        currentCoefficient = nextCoefficient;
    }
    if (previousRemainder != 1) {
        throw CryptoError("число " + std::to_string(value) + " не имеет обратного по модулю " +
                          std::to_string(modulus));
    }
    int inverse = previousCoefficient % static_cast<int>(modulus);
    if (inverse < 0) {
        inverse += static_cast<int>(modulus);
    }
    return static_cast<std::uint32_t>(inverse);
}

// Ключи

RsaKeys makeKeys(std::uint32_t firstPrime, std::uint32_t secondPrime,
                 std::uint32_t publicExponent) {
    if (firstPrime < MIN_MANUAL_PRIME || secondPrime < MIN_MANUAL_PRIME) {
        throw CryptoError("простые числа должны быть не меньше " +
                          std::to_string(MIN_MANUAL_PRIME));
    }
    if (!isPrime(firstPrime)) {
        throw CryptoError("число p = " + std::to_string(firstPrime) + " не является простым");
    }
    if (!isPrime(secondPrime)) {
        throw CryptoError("число q = " + std::to_string(secondPrime) + " не является простым");
    }
    if (firstPrime == secondPrime) {
        throw CryptoError("числа p и q должны быть различными");
    }
    // Проверка n = p * q < 2^30 без переполнения: p < 2^30 / q.
    if (firstPrime > (MAX_MODULUS - 1) / secondPrime) {
        throw CryptoError("произведение p * q должно быть меньше 2^30 = " +
                          std::to_string(MAX_MODULUS));
    }
    const std::uint32_t modulus = firstPrime * secondPrime;
    const std::uint32_t eulerPhi = (firstPrime - 1) * (secondPrime - 1);

    if (publicExponent <= 1 || publicExponent >= eulerPhi) {
        throw CryptoError("e должно удовлетворять условию 1 < e < ф(n) = " +
                          std::to_string(eulerPhi));
    }
    if (greatestCommonDivisor(publicExponent, eulerPhi) != 1) {
        throw CryptoError("e = " + std::to_string(publicExponent) +
                          " и ф(n) = " + std::to_string(eulerPhi) + " не взаимно просты");
    }

    RsaKeys keys{};
    keys.modulus = modulus;
    keys.publicExponent = publicExponent;
    keys.privateExponent = modularInverse(publicExponent, eulerPhi);
    keys.isEducational = true;
    return keys;
}

RsaKeys generateKeys() {
    std::random_device randomDevice;
    std::mt19937 generator(randomDevice());
    std::uniform_int_distribution<std::uint32_t> primeRange(MIN_GENERATED_PRIME,
                                                            MAX_GENERATED_PRIME);
    while (true) {
        std::uint32_t firstPrime = primeRange(generator);
        while (!isPrime(firstPrime)) {
            firstPrime = primeRange(generator);
        }
        std::uint32_t secondPrime = primeRange(generator);
        while (!isPrime(secondPrime) || secondPrime == firstPrime) {
            secondPrime = primeRange(generator);
        }
        const std::uint32_t eulerPhi = (firstPrime - 1) * (secondPrime - 1);
        if (greatestCommonDivisor(DEFAULT_PUBLIC_EXPONENT, eulerPhi) == 1) {
            RsaKeys keys = makeKeys(firstPrime, secondPrime, DEFAULT_PUBLIC_EXPONENT);
            keys.isEducational = false;
            return keys;
        }
        // Редкий случай: e не взаимно просто с φ(n) — выбираем другие p и q.
    }
}

bool keysExist() {
    return fileExists(cfg::KEYS_FILE);
}

void saveKeys(const RsaKeys& keys) {
    KeyFileRecord keyRecord{};
    std::memcpy(keyRecord.signature, KEY_SIGNATURE, sizeof(KEY_SIGNATURE));
    keyRecord.version = KEY_FORMAT_VERSION;
    keyRecord.modulus = keys.modulus;
    keyRecord.publicExponent = keys.publicExponent;
    keyRecord.privateExponent = keys.privateExponent;
    keyRecord.isEducational = keys.isEducational ? 1 : 0;

    const std::string temporaryPath = cfg::KEYS_FILE + ".tmp";
    {
        std::ofstream output(temporaryPath, std::ios::binary | std::ios::trunc);
        if (!output.is_open()) {
            throw FileWriteError("не удалось создать файл ключей «" + cfg::KEYS_FILE + "»");
        }
        output.write(reinterpret_cast<const char*>(&keyRecord), sizeof(keyRecord));
        output.flush();
        if (!output) {
            throw FileWriteError("ошибка записи файла ключей «" + cfg::KEYS_FILE + "»");
        }
    }
    replaceFile(temporaryPath, cfg::KEYS_FILE);
}

RsaKeys loadKeys() {
    if (!keysExist()) {
        throw CryptoError("ключи электронной подписи не созданы. Создайте их в меню "
                          "«Электронная подпись»");
    }
    std::ifstream input(cfg::KEYS_FILE, std::ios::binary);
    if (!input.is_open()) {
        throw FileOpenError("нет доступа к файлу ключей «" + cfg::KEYS_FILE + "»");
    }
    KeyFileRecord keyRecord{};
    input.read(reinterpret_cast<char*>(&keyRecord), sizeof(keyRecord));
    if (!input || std::memcmp(keyRecord.signature, KEY_SIGNATURE, sizeof(KEY_SIGNATURE)) != 0 ||
        keyRecord.version != KEY_FORMAT_VERSION || keyRecord.modulus < 2 ||
        keyRecord.modulus >= MAX_MODULUS || keyRecord.publicExponent < 2 ||
        keyRecord.privateExponent < 1) {
        throw FileFormatError("файл ключей «" + cfg::KEYS_FILE + "» повреждён");
    }
    RsaKeys keys{};
    keys.modulus = keyRecord.modulus;
    keys.publicExponent = keyRecord.publicExponent;
    keys.privateExponent = keyRecord.privateExponent;
    keys.isEducational = keyRecord.isEducational == 1;
    return keys;
}

// Подпись

std::uint32_t hashToNumber(const Digest& digest, std::uint32_t modulus) {
    const std::uint32_t firstFourBytes = (static_cast<std::uint32_t>(digest[0]) << 24) |
                                         (static_cast<std::uint32_t>(digest[1]) << 16) |
                                         (static_cast<std::uint32_t>(digest[2]) << 8) |
                                         (static_cast<std::uint32_t>(digest[3]));
    return firstFourBytes % modulus;
}

std::uint32_t signHash(std::uint32_t hashNumber, const RsaKeys& keys) {
    return powerModulo(hashNumber, keys.privateExponent, keys.modulus);
}

bool verifySignature(std::uint32_t hashNumber, std::uint32_t signatureValue,
                     const RsaKeys& keys) {
    return powerModulo(signatureValue, keys.publicExponent, keys.modulus) == hashNumber;
}

}
