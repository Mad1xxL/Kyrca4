#pragma once

#include <cstdint>

#include "sha256.h"

// Ключи RSA.
struct RsaKeys {
    std::uint32_t modulus;          // n = p * q
    std::uint32_t publicExponent;   // e, взаимно простое с φ(n)
    std::uint32_t privateExponent;  // d, такое что e * d ≡ 1 (mod φ(n))
    bool isEducational;             // true — ключи введены вручную (учебный режим)
};

#pragma pack(push, 1)
struct KeyFileRecord {
    char signature[4];              // метка формата "RKEY"
    std::uint32_t version;
    std::uint32_t modulus;
    std::uint32_t publicExponent;
    std::uint32_t privateExponent;
    std::uint8_t isEducational;
    std::uint8_t reserved[3];
};
#pragma pack(pop)

const std::uint32_t MAX_MODULUS = 1u << 30;            // n < 2^30
const std::uint32_t DEFAULT_PUBLIC_EXPONENT = 65537;   // стандартное e = 2^16 + 1
const std::uint32_t MIN_GENERATED_PRIME = 16384;       // 2^14
const std::uint32_t MAX_GENERATED_PRIME = 32767;       // 2^15 - 1
const std::uint32_t MIN_MANUAL_PRIME = 11;

namespace sig {

// Математика

//mod modulus без переполнения 32 бит.
std::uint32_t multiplyModulo(std::uint32_t firstFactor, std::uint32_t secondFactor,
                             std::uint32_t modulus);

//быстрое возведение в степень.
std::uint32_t powerModulo(std::uint32_t base, std::uint32_t exponent, std::uint32_t modulus);

// Проверка на простоту перебором делителей до квадратного корня.
bool isPrime(std::uint32_t number);

// Наибольший общий делитель (алгоритм Евклида).
std::uint32_t greatestCommonDivisor(std::uint32_t first, std::uint32_t second);

// Обратный элемент
std::uint32_t modularInverse(std::uint32_t value, std::uint32_t modulus);

// Ключи

// Случайные ключи: простые p, q из [2^14; 2^15), e = 65537.
RsaKeys generateKeys();

// Ключи из заданных p, q и e 
RsaKeys makeKeys(std::uint32_t firstPrime, std::uint32_t secondPrime,
                 std::uint32_t publicExponent);

bool keysExist();
void saveKeys(const RsaKeys& keys);
RsaKeys loadKeys();  // бросает CryptoError, если ключей нет или файл повреждён

// Подпись

// Число h: первые 4 байта хеша как целое число, взятое по модулю n.
std::uint32_t hashToNumber(const Digest& digest, std::uint32_t modulus);

// s = h^d mod n
std::uint32_t signHash(std::uint32_t hashNumber, const RsaKeys& keys);

// Проверка: s^e mod n == h
bool verifySignature(std::uint32_t hashNumber, std::uint32_t signatureValue, const RsaKeys& keys);

}
