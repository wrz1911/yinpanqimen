# HTTP 历史异步化与设置面板（第 51 轮）

> 日期：2026-12-21。前置：
> [`LIBLIUI-2026-12-21-HTTP-HISTORY.md`](LIBLIUI-2026-12-21-HTTP-HISTORY.md)、
> [`LIBLIUI-2026-12-21-LIVE-FONTS.md`](LIBLIUI-2026-12-21-LIVE-FONTS.md)。

## 1. 历史操作异步化（P0）

- 本地 `HistoryStore` 保持同步路径；只有 HTTP 后端把 `list/save/load/remove`
  放进单个 `std::jthread` worker。
- worker 完成后通过 `Application::post` 把结果投回主线程；主线程再做
  `ViewState` 更新、`rebuild()` 和 `request_frame()`。
- `ViewState::history_activity`（listing / loading / saving / deleting）驱动：
  - 工具栏 `历史…` / `存盘中` 标签；
  - 历史弹层内的“正在加载 / 读取 / 保存 / 删除”状态；
  - 失败时弹层显示错误与重试按钮（`ctl.history.retry`），以及顶部 `Notice` toast。
- 每次异步请求持有递增的 `history_generation`；完成时校验代数。
- 运行中重复触发历史动作会被拒绝并提示，不允许并发第二个 HTTP 请求。
- 关闭弹层不取消已开始的请求；列表完成时只有弹层仍打开才写入条目。

## 2. 设置面板（P1）

- 工具栏新增 `ctl.action.settings`（设置）。
- 设置弹层内：
  - 主题：浅色 / 深色 / 高对比循环，切换时清 `theme_text` 并重建 Theme；
  - 五族字体（拉丁 / 中文 / 数字 / 歌词 / 备用）用 `‹ ›` 在系统字体族中循环，
    空值表示默认；
  - 中文 / 歌词使用 `core::list_system_fonts()` 的 CJK 标记过滤；
  - 历史后端标签显示 `本地 JSON` 或 `--history-url`；
  - “恢复默认字体”按钮。
- 字体修改立即调用 `apply_fonts`：`Application::set_fonts`（next frame）+
  `Engine::set_fonts` + `LayoutCache` 重置；快照仍记录五族字体。
- 设置弹层在 1024×680 与 1440×900 均有 `probe popups` 诊断零检查。

## 3. 测试

- `scripts/async_history_smoke.py`：
  - 参考服务 `--delay-ms 1500`；
  - 保存与打开历史的 `act` 调用 1 秒内返回，LAP 快照仍快速可读；
  - 打开历史先出现 loading 弹层，后出现条目；
  - 慢列表请求中途终止服务，弹层出现重试，应用存活；
  - 离线保存/重试不阻塞，日志出现 `save failed` / `history list failed`。
- `scripts/settings_smoke.py`：1024×680 设置控件边界、主题/中文字体切换、
  快照字段、恢复默认字体。
- `yinpanqimen_probe popups`：settings + history + notice 同时打开时的
  1440×900 / 1024×680 诊断为零。
- 原有 `persistence/font/remote smoke`、`--selftest` 36 行、`lap_smoke` 30 项通过。

## 4. 边界

- HTTP 请求仍由单 worker 串行化；没有取消网络请求，关闭弹层只阻止结果写回。
- 字体列表在第 52 轮前由宿主 `fc-list` 命令生成；第 52 轮改用 libliui 公共字体枚举 API。
- 设置面板不修改 `--state-dir` / `--export-dir`，也不切换本地/HTTP 后端；
  这些仍由启动参数决定。
- 无认证 / TLS / 离线队列 / 冲突合并。
