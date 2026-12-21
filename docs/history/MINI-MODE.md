# Mini 模式后端契约

> 状态：后端接口已定义（第 56 轮）；前端界面已在第 58 轮实现（见下"前端实现"），
> 第 59 轮用 LAP 注入 `double_click` 验证了切换。文件已归档到 history/；当前交接看
> [../HANDOVER.md](../HANDOVER.md)。

## 可见区域

`src/mini_mode.hpp` 的 `MiniModeContract` 定义 Mini 激活时可见区域：

| 区域 | Mini 默认 | 完整模式 |
|---|---|---|
| toolbar | 可见 | 可见 |
| top_info | 可见 | 可见 |
| board | 可见 | 可见 |
| tools | 可见 | 可见 |
| nav | 隐藏 | 可见 |
| side | 隐藏 | 可见 |

默认内容尺寸 1200×680，最小 1024×680（与当前窗口下限一致）。

## 交互

- 双击中宫（`board.palace.5`）切换 Mini / 完整；
- 窗口标题栏、右键菜单或命令接口可以作为额外触发；
- 切换不改变 `ViewState::request`、选盘型、选中宫、滚动/rotation 等业务状态；
- Mini 是窗口/会话状态，默认不写入 `last.json`；若产品需要，前端可显式加到
  `ViewSnapshot`。

## 后端数据

Mini 模式不新增盘面/业务字段：盘面数据仍由 `ChartData` 提供，`build_scene` 只用
`ViewState`。后端只提供可见区域契约，不保存节点或坐标。

## 前端实现（第 58 轮）

- `ViewState::mini`；`build_scene` 按 `mini_mode_contract()` 隐藏左右栏（`panel.nav` /
  `panel.side`），工具列在 1200 宽下按 `show_tools` 保留（高度 < 740 走紧凑）。
- 入口：工具栏 `ctl.mini`（非紧凑显示；Mini 且宽 ≥ 1180 显示"完整"）+ 双击中宫
  `board.palace.5`（`PointerEvent::double_click`）。
- 窗口：进入 Mini 时缩到 1200×680，退出恢复原尺寸（截图 / 自测模式不动窗口）。
- 无障碍：`board.palace.5` 的 World description 带「单击选中，双击切换 Mini」。
- 已验证：LAP 注入 `double_click`（与真实输入同一条 `inject_pointer` 路径）到中宫 →
  左右栏节点消失 / 回来（第 59 轮 `lap_smoke`）。
- 仍未做：右键菜单 / 命令入口；真实鼠标双击与合成器约束的人工验证。
