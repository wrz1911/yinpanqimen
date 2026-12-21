# libliui 节点级缩放采用记录（B-735）

> 日期：2026-12-21。libliui 提交：`de6035d`（`feat(xun): 增加节点级缩放`）。
> 前置：[`../HANDOVER.md`](../HANDOVER.md) 第 44 轮；本记录归档在 history 是因为
> 对应能力已经接入。

## 1. 缺口与结论

之前所有按压反馈只有颜色 / 透明度变化，没有节点级缩放；`text_scale` 只影响
文字。B-735 增加：

- `Style::scale` 与 `Style::scale_channel`；
- 绘制时用 Canvas 已有的 `save / translate / scale / translate` 围绕节点 box
  中心缩放；
- 布局、命中、World 投影都不变；缩放只影响绘制；
- `scale <= 0` 或非有限值报 `scale_invalid` 并回退 1；
- JSON/schema/cache/merge 同步；feature `node_scale`（62）、diagnostics 35。

## 2. 应用侧改动

- `make_chip`、工具栏四个 ui chip、工具按钮、窗口按钮设置
  `scale_channel = "<id>.scale.press"`；
- 主循环在 NodeAnim 推进后把 `id.scale.press` 通道设为
  `1 - 0.025 * press`。
- 按压时按钮轻微缩小，松开恢复；没有改变命中框。

## 3. 验证

- libliui：
  - `core.xun` 覆盖 scale 通道与 `scale_invalid`；
  - `core.xun_json` 覆盖字段往返；
  - `core.xun_draw` 用 `libliui_core_canvas_get_transform` 断言 0.5 缩放矩阵；
- yinpanqimen：
  - 重建通过；
  - 默认 `--selftest` PASS（36 行 ok，含 13 项场景诊断）；
  - `scripts/lap_smoke.py` 30 项 PASS；
  - 默认 / 选中宫截图正常。

## 4. 同时修正的文档残留

第 44 轮文档归档后仍有几处旧数字/旧状态：

- README 的阶段还是第 43 轮、命令行验证注释还是 34 行 / 11 项；
- README 说 `AgencyFrameSnapshot` 复制件尚未回填 `frame_generation`；
- DEVLOG 的“现在的规模”还是 34 行 / 11 项；
- HANDOVER 的归档篇数与 history 实际篇数不一致（新增本文后为 23）。

本轮一并修正；`history/README` 也登记本文。

## 5. 边界

- 缩放是绘制变换，不改变布局与命中；需要布局参与缩放的场景不使用此字段；
- 仍没有弹层毛玻璃、求解器自动时钟、任意字体家族；
- 没有用真实按压中间帧截图验证缩放幅度，矩阵测试覆盖了变换本身。
