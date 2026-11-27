// Copyright 2026 Zhou Shuai. All rights reserved.
// 用户认证模块：注册、登录、口令加盐哈希。

#ifndef CODE_INCLUDE_AUTH_SERVICE_H_
#define CODE_INCLUDE_AUTH_SERVICE_H_

#include <cstdint>
#include <string>

#include "model.h"
#include "repository.h"
#include "status.h"

namespace accounting {

// 登录会话，保存当前登录用户。
struct Session {
  bool logged_in = false;
  int64_t user_id = kInvalidId;
  std::string username;
  std::string nickname;
};

class AuthService {
 public:
  explicit AuthService(Repository* repository) : repository_(repository) {}

  // 注册新用户。用户名唯一，口令以加盐哈希保存。
  Status Register(const std::string& username, const std::string& password,
                  const std::string& nickname, int64_t* user_id);

  // 登录，成功时填充会话。
  Status Login(const std::string& username, const std::string& password,
               Session* session);

  const User* FindUser(int64_t user_id) const;
  const User* FindByUsername(const std::string& username) const;

 private:
  Repository* repository_;
};

}  // namespace accounting

#endif  // CODE_INCLUDE_AUTH_SERVICE_H_
