# 实验四 · 基于多线程的多人聊天室（Qt 5.9 / C++）

一个 subdirs 工程，包含服务器 `ChatServer` 与客户端 `ChatClient` 两个子项目，
实现多客户端在线聊天、广播、私聊、在线用户列表同步，以及断线 / 异常退出处理。
服务器使用 `QTcpServer + QThreadPool`，每个连接由线程池中的一个工作线程独立收发。

## 1. 目录结构

```
Experiment4_ChatRoom/
├── ChatRoom.pro            # subdirs 总工程
├── common/
│   ├── protocol.h          # JSON 协议 + 长度前缀分帧器（两端共用）
│   └── style.h             # 两端共用的 QSS 样式
├── server/
│   ├── server.pro
│   ├── main.cpp
│   ├── chatserver.h/.cpp   # 监听、用户表、广播、私聊转发、停止
│   ├── clientsession.h/.cpp# 一个连接 = 一个 QRunnable 任务
│   └── serverwindow.h/.cpp # 服务器控制台界面
├── client/
│   ├── client.pro
│   ├── main.cpp            # 支持 --name/--server/--port 直接登录
│   ├── chatclient.h/.cpp   # 非阻塞 socket、解帧、分发
│   └── clientwindow.h/.cpp # 登录页 + 聊天页
├── build/                  # qmake 影子构建目录（可删除）
├── bin/                    # 已部署 Qt DLL，可直接双击运行
└── screenshots/            # 功能测试截图
```

## 2. 编译与运行

环境：Windows 10/11 + Qt 5.9.1 (MinGW 5.3 32bit)。

```bat
set PATH=D:\Qt\5.9.1\mingw53_32\bin;D:\Qt\Tools\mingw530_32\bin;%PATH%
cd /d C:\Users\user\Desktop\Experiment4_ChatRoom\build
qmake ..\ChatRoom.pro -spec win32-g++ "CONFIG+=release"
mingw32-make -j8
```

也可以直接用 Qt Creator 打开 `ChatRoom.pro` 构建运行。
`bin\` 目录已用 windeployqt 部署运行库，可直接双击 `ChatServer.exe` / `ChatClient.exe`。

多开客户端测试（昵称写在命令行里，启动后自动登录）：

```bat
ChatClient.exe --name 张三
ChatClient.exe --name 李四
ChatClient.exe --name 王五
```

## 3. 通信协议

TCP 是字节流，直接按行读 JSON 会遇到粘包 / 拆包。本工程在每条 JSON 前加
4 字节大端长度，接收端用 `Protocol::FrameReader` 增量解析：

```
+--------+---------------------------+
| 4 字节 |  N 字节 UTF-8 紧凑 JSON    |
| 长度 N |  {"type":"message",...}   |
+--------+---------------------------+
```

| type | 方向 | 关键字段 | 说明 |
| --- | --- | --- | --- |
| `login` | C→S | `username` | 登录，昵称 1~16 字符、不可重名 |
| `login_ok` | S→C | `username`、`time` | 登录成功 |
| `login_fail` | S→C | `reason` | 昵称重复 / 非法 |
| `message` | S→C | `sender`、`text`、`time` | 群聊广播（发送者也会收到一份） |
| `private` | S→C | `sender`、`target`、`text`、`time` | 私聊转发给目标 |
| `private_ack` | S→C | 同上 | 私聊回执给发送者 |
| `userlist` | S→C | `users[]`、`count` | 全量在线列表，客户端整体替换 |
| `system` | S→C | `text`、`level` | 加入 / 离开 / 错误提示 |
| `logout` | C→S | — | 主动退出 |

## 4. 线程模型（答辩要点）

| 对象 | 所属线程 | 说明 |
| --- | --- | --- |
| `ChatServer` / `QTcpServer` / 窗口 | 主（GUI）线程 | 只负责 accept、维护用户表、发信号刷新界面 |
| `ClientSession`（QRunnable） | `QThreadPool` 工作线程 | 每个连接一个任务，`run()` 内创建 `QTcpSocket` 并循环收发 |
| `QTcpSocket`（服务器侧） | 创建它的工作线程 | socket 只在所属线程读写，绝不跨线程直接 write |
| `ChatClient` 的 socket | GUI 线程 | 非阻塞 + `readyRead`，收发不阻塞界面 |

跨线程通信：
- 工作线程 → 主线程：`logLine` / `userListChanged` / `onlineCountChanged` 信号，跨线程自动走队列连接。
- 主线程 / 其他连接 → 某连接：`ClientSession::enqueue()` 把待发帧放进该会话的 `m_outbox`（`QMutex` 保护），
  由该会话自己的工作线程取出并 `write()`，保证"谁创建 socket 谁读写"。
- 共享数据：`m_sessions`、`m_users` 由 `QMutex` 保护，锁顺序固定为"服务器锁 → 会话锁"，避免死锁。

## 5. 关键设计

- **广播不重复不遗漏**：服务器以用户名为键维护 `QHash<QString, ClientSession*>`，广播时每个会话只 `enqueue` 一次；
  客户端不做本地回显，只显示服务器回来的消息，因此不会出现"自己发一遍、服务器再回一遍"的重复。
- **粘包 / 拆包**：长度前缀 + 缓冲区增量解析，一次 `readyRead` 内的多条消息全部处理。
- **异常断开**：`waitForReadyRead` 超时轮询 + 状态检查，进程被杀（RST/FIN）时工作线程退出，
  `removeSession()` 从用户表移除并广播 `userleft`，其他客户端列表立即同步。
- **停止服务器**：先 `close()` 停止监听，再置停止标志、等待线程池 `waitForDone(3000)`，最后清空用户表，避免退出时崩溃。
- **界面不卡**：服务器所有 socket 读写都在工作线程；客户端 socket 非阻塞；日志通过队列信号回主线程。

## 6. 测试用例

| 编号 | 场景 | 预期 | 结果 |
| --- | --- | --- | --- |
| T1 | 3 个客户端同时在线 | 用户列表 3 人，工作线程 3/16，各自线程 ID 不同 | 通过 |
| T2 | 群聊广播 | 3 个客户端都收到且只收到一次 | 通过 |
| T3 | 连续快速发送 4 条 | 服务端逐条 RX/BC，客户端无重复、无丢失 | 通过 |
| T4 | 双击成员私聊 | 仅目标收到，发送者收到回执 | 通过 |
| T5 | 客户端点"退出" | 服务器在线 2 人，其他人列表变 2 人 | 通过 |
| T6 | 任务管理器强杀客户端 | 服务器记录断开、在线 1 人，进程不崩溃 | 通过 |
| T7 | 端口填错登录 | 红字提示 Connection refused | 通过 |
| T8 | 运行中停止服务器 | 客户端红色横幅 + 输入禁用，可重新登录 | 通过 |

截图见 `screenshots/`，报告中的编号与文件名一致。

## 7. AI 辅助开发记录（摘要）

- **问题**：需要在一台电脑上稳定跑 3 个以上客户端，广播不能重复，任一客户端被杀服务器不能崩。
- **提示词**：要求 AI 用 `QTcpServer + QThreadPool` 写服务器，每个连接独立线程；自定义 JSON 协议；
  广播去重；断线要能清理用户表；Qt 5.9 + MinGW 可编译。
- **AI 方案**：`incomingConnection` 里 `new ClientSession(descriptor)` 交给线程池，会话内阻塞式 `waitForReadyRead` 循环收发。
- **验证**：3 客户端并发登录，服务器日志里 `工作线程 3/16`、三个不同线程 ID；每条广播日志的会话数正确；
  强杀客户端后日志出现 `用户 xxx 断开连接`，服务器仍在监听。
- **发现的问题**：① 最初把 `QTcpSocket` 建在主线程再交给子线程，运行时报
  "QSocketNotifier: Socket notifiers cannot be enabled or disabled from another thread"；
  ② 直接按行解析 JSON，快速连发时出现半条 JSON 解析失败。
- **自己的修改**：socket 改到 `run()` 内部创建，跨线程只传字节帧；协议改成 4 字节长度前缀 + 增量解帧；
  待发数据用 `QMutex` 保护的 `outbox` 投递，所有写操作回到 socket 所属线程。

## 8. 备注

- `build/` 为中间产物，提交 GitHub 时可用 `.gitignore` 忽略。
- 若要在局域网内给其他电脑连，服务器需允许 Windows 防火墙的专用网络访问，客户端地址填服务器 IPv4。
