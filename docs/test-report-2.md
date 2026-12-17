# 2 号模块测试记录

日期：2026-12-14　|　分支：`feature/reader-tests`　|　模块：`src/reader/`

## 1. 环境

| 项目 | 版本 / 路径 |
| --- | --- |
| 系统 | Windows 11 x64 |
| Qt | 6.12.0 `mingw_64`，`C:\Qt\6.12.0\mingw_64` |
| 编译器 | MinGW GCC 13.1.0（`C:\Qt\Tools\mingw1310_64`） |
| 数据库 | SQLite（Qt `QSQLITE` 驱动） |
| 测试框架 | Qt Test 6.12.0 |
| 构建 | CMake + Ninja（项目标准构建）；本次验证在受限终端用 moc + g++ 直接编译同一批源文件执行 |

## 2. 构建与运行

标准方式（普通 PowerShell）：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.12.0/mingw_64
cmake --build build
ctest --test-dir build --output-on-failure -R reader
```

或直接运行测试程序（界面用例需要显示平台或 `offscreen`）：

```powershell
$env:QT_QPA_PLATFORM = "offscreen"
.\build\tst_reader.exe
```

测试数据库放在构建目录下的 `.test-work/reader/`，每个用例独立建库、结束后删除，不污染正式数据。

## 3. 结果汇总

```
19 passed, 0 failed   （含 initTestCase / cleanupTestCase 两个钩子，业务用例 17 个）
```

- 服务层 12 例：检索 5 例 + 借还异常 7 例
- 界面层 5 例：提示、按钮状态、两页刷新

## 4. 服务层用例（`tests/tst_reader.cpp`）

| 用例 | 验证点 | 结果 |
| --- | --- | --- |
| `searchesChineseTitleAndAuthor` | 中文书名"星港"、中文作者"顾小舟"命中 DEMO-001，馆藏 2 / 可借 1 | 通过 |
| `searchesEnglishTitleAndAuthorIgnoringCase` | 自建双语书目 `The Old Man and the Sea` / `Ernest Hemingway`，`Old Man`、`hemingway`、`HEMINGWAY` 均命中 | 通过 |
| `searchesByCodeIgnoringCase` | `DEMO-001` 与 `demo-001` 均命中 | 通过 |
| `emptyResultIsOk` | 搜不存在的书名：`ok == true` 且列表为空 | 通过 |
| `hidesInactiveBooks` | 已下架 DEMO-003 搜不到；空关键字只返回 2 本在架书 | 通过 |
| `borrowRejectsNoStock` | DEMO-002 可借 0 时借书被拒绝，错误码 `NoStock` | 通过 |
| `borrowRejectsDuplicateBorrow` | 读者甲已借 DEMO-001，重复借返回 `AlreadyBorrowed` | 通过 |
| `borrowRejectsInactiveBook` | 借已下架图书被拒绝（`BookInactive` 或 `NotFound`） | 通过 |
| `returnRejectsAlreadyReturned` | 同一记录还两次，第二次返回 `AlreadyReturned` | 通过 |
| `returnRejectsForeignLoan` | 读者甲归还读者乙的借阅记录被拒绝，错误码 `NotOwner` | 通过 |
| `disabledReaderIsRejected` | 停用读者借书被拒绝（`AccountInactive` 或 `NoPermission`） | 通过 |
| `invalidSessionIsRejected` | 空会话调用 search / borrow / listLoans 均被拒绝，错误码 `NoPermission` | 通过 |

## 5. 界面层用例

| 用例 | 验证点 | 结果 |
| --- | --- | --- |
| `emptyKeywordShowsHint` | 空关键字：表格 0 行，状态栏出现"请输入关键字" | 通过 |
| `noStockRowDisablesBorrowButton` | 选中可借为 0 的行后"借阅选中图书"禁用 | 通过 |
| `borrowRefreshesBothPages` | 借出后查书页可借 2→1，我的借阅多出一条"未归还" | 通过 |
| `returnUpdatesStatusAndRestoresStock` | 归还后状态变为"已归还"、按钮禁用、查书页可借恢复 1 | 通过 |
| `failureIsReportedAndStockStillRefreshes` | 绕过界面把库存改为 0 后点借阅：捕获"借阅失败"提示、`QSignalSpy` 计数 1、界面可借变为 0、按钮禁用 | 通过 |

## 6. 验收标准对照

| 验收点 | 覆盖用例 |
| --- | --- |
| 中文和英文分别搜索同一本书，并用作者中英文名检索 | `searchesChineseTitleAndAuthor`、`searchesEnglishTitleAndAuthorIgnoringCase` |
| 核对馆藏量、可借量和借还状态 | 上述检索用例 + `borrowRefreshesBothPages`、`returnUpdatesStatusAndRestoresStock` |
| 无结果有提示 | `emptyResultIsOk`（服务层）、`emptyKeywordShowsHint` |
| 无库存提示与按钮状态 | `borrowRejectsNoStock`、`noStockRowDisablesBorrowButton` |
| 重复借同一本书被拒 | `borrowRejectsDuplicateBorrow` |
| 重复归还是被拒 | `returnRejectsAlreadyReturned` |
| 借还成功后两页显示同步更新 | `borrowRefreshesBothPages`、`returnUpdatesStatusAndRestoresStock` |
| 两个演示读者的「我的借阅」互相隔离 | `returnRejectsForeignLoan` + 读者甲只看到自己的 1 条记录 |
| 操作失败有反馈且库存回到真实值 | `failureIsReportedAndStockStillRefreshes` |

## 7. 关键设计说明

1. **failure 提示可测**：新增 `src/reader/uinotifier.*`，把 `QMessageBox` 收口到可注入的
   `readerui::reportFailure`；未注入时行为不变，测试注入记录器后不会阻塞模态循环。
2. **双语检索不依赖千册数据**：用例内自建中英文书目验证检索能力；千册演示库（PR #10）
   合入后，再用真实数据复核一次。
3. **"失败也刷新"被锁定**：`failureIsReportedAndStockStillRefreshes` 用 `QSignalSpy` 断言
   `libraryDataChanged` 确实发射，界面随后显示真实库存 0。

## 8. 已知限制

1. 千册双语演示库合入后，需要做一次真实数据的中英文检索复核；
2. 主要界面截图待真机用 `--demo` 运行后补充到 `docs/images/`；
3. 本记录的 19 项结果来自 moc + g++ 直连构建（终端受限）；本机标准 CMake 构建的
   `ctest --output-on-failure -R reader` 请再跑一次确认；
4. 首版范围外：续借、预约、并发压力测试。

## 9. 手工验收步骤（`--demo` 模式）

```powershell
.\build\qt_library_management.exe --demo
```

1. 用 `demo-reader-a` / `Reader123` 登录；
2. 搜 `DEMO-001`，可借 1 → 选中后点"借阅选中图书"，可借变 0；
3. 进「我的借阅」看到一条"未归还"（另有历史记录按筛选条件显示）；
4. 选中后点"归还选中记录"，状态变为"已归还"，回查书页可借恢复为 1；
5. 搜 `DEMO-002`（可借 0）：该行灰色、按钮禁用；
6. 搜不存在的书名：状态栏显示"没有找到匹配的图书"；
7. 退出后用 `demo-reader-b` / `Reader123` 登录，确认「我的借阅」看不到读者甲的记录。
