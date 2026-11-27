// Copyright 2026 Zhou Shuai. All rights reserved.
// 用户认证模块实现。

#include "auth_service.h"

#include "password.h"
#include "util.h"

namespace accounting {

Status AuthService::Register(const std::string& username,
                             const std::string& password,
                             const std::string& nickname,
                             int64_t* user_id) {
  const std::string clean_username = util::Trim(username);
  if (clean_username.size() < 3 || clean_username.size() > 32) {
    return Status::Error("用户名长度需在 3~32 个字符之间");
  }
  for (char ch : clean_username) {
    const bool valid = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                       (ch >= '0' && ch <= '9') || ch == '_' || ch == '-';
    if (!valid) {
      return Status::Error("用户名只能包含字母、数字、下划线与短横线");
    }
  }
  if (password.size() < 6) {
    return Status::Error("密码长度不能少于 6 位");
  }
  if (FindByUsername(clean_username) != nullptr) {
    return Status::Error("用户名已存在");
  }

  std::lock_guard<std::mutex> lock(repository_->mutex());
  User user;
  user.id = repository_->NewUserId();
  user.username = clean_username;
  user.salt = PasswordHasher::GenerateSalt();
  user.password_hash = PasswordHasher::Hash(password, user.salt);
  user.nickname = nickname.empty() ? clean_username : util::Trim(nickname);
  user.created_at = util::Now();
  repository_->users().push_back(user);
  repository_->Save();
  if (user_id != nullptr) {
    *user_id = user.id;
  }
  return Status::Ok("注册成功");
}

Status AuthService::Login(const std::string& username,
                          const std::string& password, Session* session) {
  const User* user = FindByUsername(util::Trim(username));
  if (user == nullptr) {
    return Status::Error("用户名或密码错误");
  }
  if (!PasswordHasher::Verify(password, user->salt, user->password_hash)) {
    return Status::Error("用户名或密码错误");
  }
  if (session != nullptr) {
    session->logged_in = true;
    session->user_id = user->id;
    session->username = user->username;
    session->nickname = user->nickname;
  }
  return Status::Ok("登录成功");
}

const User* AuthService::FindUser(int64_t user_id) const {
  for (const User& user : repository_->users()) {
    if (user.id == user_id) {
      return &user;
    }
  }
  return nullptr;
}

const User* AuthService::FindByUsername(const std::string& username) const {
  for (const User& user : repository_->users()) {
    if (user.username == username) {
      return &user;
    }
  }
  return nullptr;
}

}  // namespace accounting
