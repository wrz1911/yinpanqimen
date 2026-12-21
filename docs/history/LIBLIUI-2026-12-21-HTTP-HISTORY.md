# HTTP + SQLite 服务端历史（第 50 轮）

> 日期：2026-12-21。前置：
> [`LIBLIUI-2026-12-21-PERSISTENCE.md`](LIBLIUI-2026-12-21-PERSISTENCE.md)、
> [`LIBLIUI-2026-12-21-LIVE-FONTS.md`](LIBLIUI-2026-12-21-LIVE-FONTS.md)。

## 1. 协议

`scripts/history_server.py` 提供参考服务（Python stdlib HTTP + SQLite）：

| 方法 | 路径 | 语义 |
|---|---|---|
| GET | `/v1/history` | 按 `saved_at` 倒序返回 `entries` |
| POST | `/v1/history` | 请求 `{"snapshot": {...}}`，服务端分配 id/saved_at，返回 `entry` |
| GET | `/v1/history/<id>` | 返回 `entry` 与 `snapshot` |
| DELETE | `/v1/history/<id>` | 硬删除；不存在返回 404 |
| GET | `/health` | 存活探针 |

- 条目不可变，没有更新接口；
- 服务端是权威存储；客户端动作即时写穿，列表刷新即可看到其他客户端变更；
- 没有离线队列、合并或重放；并发保存生成不同 id；删除是硬删除；
- 默认绑定 `127.0.0.1`，无认证；这是本机参考服务，不是公网服务。

## 2. 客户端

- `src/history_http.hpp/.cpp`：`HttpHistorySource` 实现 `HistorySource`；
- libcurl 同步请求，连接超时 2 s、总超时 8 s；`--history-url URL` 启用；
- 未传 `--history-url` 时仍使用本地 JSON `HistoryStore`；
- 历史弹层、恢复、删除、保存按钮不变，只是 `HistorySource` 换实现；
- `scripts/remote_history_smoke.py` 启动参考服务 + 应用，保存两条、恢复一条、
  删除另一条，并直接查询服务端列表确认写穿；另一个 HTTP 客户端直接写入的条目
  也会出现在应用下次打开的历史弹层里。

## 3. 验证

- `python3 scripts/remote_history_smoke.py`：`remote history smoke passed`；
- `python3 scripts/persistence_smoke.py`：本地 JSON 路径仍通过；
- `--selftest` 36 行 ok、`lap_smoke.py` 30 项通过。

## 4. 边界

- 第 51 轮后 HTTP 操作异步执行；服务不可达时返回错误并显示重试，不自动重试；
- 没有认证、TLS、多用户隔离、增量同步、冲突合并或离线缓存；
- 参考服务用 Python 标准库，适合本机验收；真正部署需要独立后端与认证。

## 5. 调研依据

- HTTP 条件请求与 ETag / `If-Match` 的 412 并发语义是“先读后写”冲突检测的
  通用做法；本实现只做不可变条目 + 硬删除，因此没有启用 ETag。
  [RFC 9110](https://httpwg.org/specs/rfc9110.html#PUT)、
  [Microsoft 并发控制](https://learn.microsoft.com/zh-HK/partner-center/marketplace-offers/cloud-partner-portal-api-concurrency-control#1)
- 服务端消息历史 + SQLite + REST 的参考形态（列表 / 导入 / 清空）。
  [amux 服务端历史提交](https://github.com/mixpeek/amux/commit/a309b62d88575b6c54e411102a3c358ecec8ed12#1)
