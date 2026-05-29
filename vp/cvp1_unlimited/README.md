# cvp1_unlimited 功能分解和测试

这个目录复现的是 CVP1 4.030 代码的 load-only 接入版。现有 ChampSim VP trace 只有 load value，所以 ChampSim 正常路径只对 load 调用 value prediction/update；非 load 指令只用于 speculative path/history update。

## 子预测器

1. E-Stride
   - 入口：`getPredStride` / `UpdateStridePred`
   - 预测：按 PC 查 3-way skewed stride table，命中且 confidence 足够时用 `LastValue + (inflight + 1) * Stride`。
   - 训练：commit 时用当前 value 和上一 value 得到 stride，正确则增 confidence/usefulness，错误则降 confidence 并重启该 PC 的 stride 序列。
   - 测试：`E-stride prediction trigger`

2. HCVP
   - 入口：`ValueCorrelationPredictor::getPrediction` / `ValueCorrelationPredictor::updatePredictor`
   - 预测：用 `(global BHR, PC, piece)` 形成 context，查 SHT/BVT/VPT；confidence 达阈值且最近没有 HCVP miss 时预测 `base_value + predicted_delta`。
   - 训练：commit 时更新 base value、stride history 和 delta prediction entry；confidence 更新受 latency/type/random sampling 控制。
   - 测试：`HCVP prediction trigger`

3. VSEP
   - 入口：`getPredVSEP` / `UpdateVSEPPred`
   - 预测：用 global path/target history + PC 查 tagged table，命中且 confidence 足够时返回 LCVT 中该 PC 的 last committed value。
   - 训练：commit 时更新 LCVT；tag entry 正确则增 confidence/usefulness，错误则 smart reset 或重新分配。
   - 测试：`VSEP prediction trigger`

4. VTAGE
   - 入口：`getPredVtage` / `UpdateVtagePred`
   - 预测：用 global path/target history + PC 查多历史长度 tagged value table，最长历史命中且 confidence 足够时返回 entry value。
   - 训练：commit 时更新命中 entry；错误时 smart reset 或在更长历史表分配新 entry。
   - 测试：`VTAGE prediction trigger`

## 组合逻辑

- `getPrediction` 的调用顺序是 E-Stride -> HCVP -> VSEP -> VTAGE。
- 后触发的预测器会覆盖前面的 `predicted_value`，所以当前代码实际 winner 优先级是：
  `VTAGE > VSEP > HCVP > E-Stride`。
- 测试：`prediction priority`

## speculative/update 逻辑

- `speculativeUpdate` 对 branch 更新 `gpath` 和 `gtargeth`；fallthrough branch 不更新。
- 对 eligible load，它会设置 `ForUpdate.todo`、instruction type、operand count 和 prediction result。
- 如果某个预测器发生 misprediction，会把对应 `LastMisp*` 计数器清零，后续一段动态指令内抑制该预测器：
  - HCVP/VTAGE：`DISTMISP = 256`
  - VSEP：`128`
- 测试：`branch/path history update gate`、`recent-mispredict suppression`

## 运行测试

```bash
cd /fact_home/ningzhiai/a_newest_champsim/ChampSim
./vp/cvp1_unlimited/run_selftest.sh
```

该测试使用合成 load/branch 序列，不依赖 SPEC trace。
