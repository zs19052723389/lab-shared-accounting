// Copyright 2026 Zhou Shuai. All rights reserved.
// 通用返回状态：封装成功/失败与提示信息。

#ifndef CODE_INCLUDE_STATUS_H_
#define CODE_INCLUDE_STATUS_H_

#include <string>

namespace accounting {

struct Status {
  bool ok = true;
  std::string message;

  static Status Ok() { return Status{true, ""}; }

  static Status Ok(const std::string& message) {
    return Status{true, message};
  }

  static Status Error(const std::string& message) {
    return Status{false, message};
  }
};

}  // namespace accounting

#endif  // CODE_INCLUDE_STATUS_H_
