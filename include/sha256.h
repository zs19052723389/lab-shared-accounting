// Copyright 2026 Zhou Shuai. All rights reserved.
// SHA-256 摘要实现（FIPS 180-4），用于口令加盐哈希。

#ifndef CODE_INCLUDE_SHA256_H_
#define CODE_INCLUDE_SHA256_H_

#include <cstdint>
#include <string>

namespace accounting {

class Sha256 {
 public:
  // 计算输入字符串的 SHA-256，返回 64 位小写十六进制串。
  static std::string HexDigest(const std::string& input);

  // 计算原始摘要字节（32 字节）。
  static void Digest(const std::string& input, unsigned char out[32]);

 private:
  static void Transform(uint32_t state[8], const unsigned char block[64]);
};

}  // namespace accounting

#endif  // CODE_INCLUDE_SHA256_H_
