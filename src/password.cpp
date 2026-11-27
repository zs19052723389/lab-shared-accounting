// Copyright 2026 Zhou Shuai. All rights reserved.
// 口令加盐哈希实现。

#include "password.h"

#include "sha256.h"
#include "util.h"

namespace accounting {

std::string PasswordHasher::GenerateSalt() { return util::RandomHex(16); }

std::string PasswordHasher::Hash(const std::string& password,
                                 const std::string& salt) {
  std::string digest = Sha256::HexDigest(salt + ":" + password);
  for (int i = 1; i < kIterations; ++i) {
    digest = Sha256::HexDigest(digest + salt);
  }
  return digest;
}

bool PasswordHasher::Verify(const std::string& password,
                            const std::string& salt,
                            const std::string& expected_hash) {
  return Hash(password, salt) == expected_hash;
}

}  // namespace accounting
