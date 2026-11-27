// Copyright 2026 Zhou Shuai. All rights reserved.
// 口令加盐哈希：每个用户独立随机盐，多次迭代 SHA-256。

#ifndef CODE_INCLUDE_PASSWORD_H_
#define CODE_INCLUDE_PASSWORD_H_

#include <string>

namespace accounting {

class PasswordHasher {
 public:
  // 迭代次数，提高暴力破解成本。
  static constexpr int kIterations = 1000;

  // 生成 16 字节（32 位十六进制）随机盐。
  static std::string GenerateSalt();

  // 计算 hash = SHA256^k(salt + ":" + password)。
  static std::string Hash(const std::string& password,
                          const std::string& salt);

  // 校验明文口令与已存哈希是否匹配。
  static bool Verify(const std::string& password, const std::string& salt,
                     const std::string& expected_hash);
};

}  // namespace accounting

#endif  // CODE_INCLUDE_PASSWORD_H_
