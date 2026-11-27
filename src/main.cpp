// Copyright 2026 Zhou Shuai. All rights reserved.
// 程序入口：解析命令行参数并启动控制台界面或演示模式。

#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

#include "console_ui.h"

namespace {

void PrintUsage() {
  std::cout << "用法：accounting [--demo] [--data <目录>]\n";
  std::cout << "  --demo        运行内置演示流程\n";
  std::cout << "  --data <目录> 指定数据目录，默认 data\n";
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
  // 控制台以 UTF-8 输出，保证中文正常显示。
  SetConsoleOutputCP(CP_UTF8);
  SetConsoleCP(CP_UTF8);
#endif

  bool demo = false;
  std::string data_dir = "data";
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--demo") {
      demo = true;
    } else if (arg == "--data" && i + 1 < argc) {
      data_dir = argv[++i];
    } else if (arg == "--help" || arg == "-h") {
      PrintUsage();
      return 0;
    } else {
      std::cout << "未知参数：" << arg << "\n";
      PrintUsage();
      return 1;
    }
  }

  accounting::ConsoleUi app(data_dir);
  if (demo) {
    return app.RunDemo();
  }
  return app.Run();
}
