# 多人共享记账系统（C++17）

软件工程实验三：软件实现与构建。本仓库把实验二的 UML 设计落地为可编译、可运行的 C++ 代码，
覆盖账本、成员、收支记录、审核、统计、预算、结算与操作日志等核心业务。

## 1. 目录结构

```
code/
├── requirements.md          # 简化后的需求规格（12 功能 + 4 非功能）
├── chat.txt                 # 访谈记录 + AI 交互记录 + 人工审查记录
├── README.md
├── CMakeLists.txt           # CMake 构建脚本
├── build.ps1                # Windows/MSVC 一键编译脚本
├── style_check.ps1          # 代码风格自检脚本
├── test_main.cpp            # 单元测试
├── model.h / model.cpp      # 领域实体与枚举
├── status.h                 # 统一返回状态
├── util.h / util.cpp        # 时间、金额、字符串工具
├── sha256.h / sha256.cpp    # SHA-256 摘要
├── password.h / password.cpp# 口令加盐哈希
├── repository.h / .cpp      # 数据访问层
├── log_service.h / .cpp     # 日志模块
├── auth_service.h / .cpp    # 用户认证模块
├── ledger_service.h / .cpp  # 账本、成员与权限模块
├── record_service.h / .cpp  # 记录与状态机模块
├── query_service.h / .cpp   # 查询统计模块
├── budget_service.h / .cpp  # 预算模块
├── settlement_service.h / .cpp # 结算模块
├── console_ui.h / .cpp      # 控制台界面
├── demo.cpp                 # 演示流程
└── main.cpp                 # 程序入口
```

## 2. 编译

### Windows（MSVC 2022）

```powershell
.\build.ps1 -Test
```

脚本会自动探测 MSVC 与 Windows SDK，编译产物输出到 `build/`：
- `build/accounting.exe`：主程序
- `build/accounting_tests.exe`：单元测试

### 跨平台（CMake）

```bash
cmake -B build
cmake --build build
```

## 3. 运行

交互式菜单：

```bash
./build/accounting --data data
```

自动演示（跑通全部核心流程并输出校验结果）：

```bash
./build/accounting --demo --data demo_data
```

运行单元测试：

```bash
./build/accounting_tests
```

## 4. 功能与实现对应

| 模块 | 文件 | 关键点 |
|---|---|---|
| 用户认证 | `auth_service.cpp` | 用户名唯一、口令加盐哈希、登录校验 |
| 账本与成员 | `ledger_service.cpp` | 三角色、权限矩阵、默认类别、创建者保护 |
| 记录与状态机 | `record_service.cpp` | 四态转换、幂等键、四字段指纹、并发唯一 |
| 查询统计 | `query_service.cpp` | 组合查询、分类/成员统计、统一口径 |
| 预算 | `budget_service.cpp` | 年月类别上限、超预算提示 |
| 结算 | `settlement_service.cpp` | 账本加锁、整单回滚、明细反查 |
| 日志 | `log_service.cpp` | 关键操作留痕、条件检索 |
| 数据访问 | `repository.cpp` | 文本持久化、重启可读 |

## 5. 代码规模

| 范围 | 行数 |
|---|---|
| 头文件（14 个） | 约 990 行 |
| 实现文件（15 个） | 约 3290 行 |
| **应用合计** | **约 4280 行** |
| 单元测试（1 个） | 约 250 行 |

满足实验“代码量略大于 1500 行”的要求（不含测试与自动生成代码）。

## 6. 设计约束落实

- 金额以“分”为单位存储，避免浮点误差。
- 口令使用随机盐 + 1000 次迭代 SHA-256，数据文件中无明文。
- 新增记录在互斥临界区内完成查重与入库，保证并发唯一。
- 结算先在内存中算完再落库，失败整单回滚。
- 统计、预算、结算统一使用“已审核且未作废”口径。
