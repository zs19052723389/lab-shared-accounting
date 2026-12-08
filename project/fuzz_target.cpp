// Copyright 2026 Zhou Shuai. All rights reserved.
// 模糊测试目标：把任意字节序列解释为金额、时间或持久化备注文本。
// 首字节作为分发标记：M = ParseMoney，T = ParseTime，R = Repository 持久化。
// 编译：clang-cl -fsanitize=fuzzer,address fuzz_target.cpp util.cpp ...
#include <cstddef>
#include <cstdint>
#include <string>

#include "repository.h"
#include "util.h"

namespace {

const char* FuzzDataDir() { return "fuzz_repo_data"; }

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, std::size_t size) {
  if (size < 2) {
    return 0;
  }
  const char tag = static_cast<char>(data[0]);
  const std::string payload(reinterpret_cast<const char*>(data + 1), size - 1);
  if (tag == 'M') {
    int64_t cents = 0;
    accounting::util::ParseMoney(payload, &cents);
  } else if (tag == 'T') {
    std::time_t value = 0;
    accounting::util::ParseTime(payload, &value);
  } else if (tag == 'R') {
    accounting::Repository repository(FuzzDataDir());
    accounting::Record record;
    record.id = 1;
    record.note = payload;
    record.fingerprint = payload;
    repository.records().push_back(record);
    repository.Save();
  }
  return 0;
}
