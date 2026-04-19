# 巨大洞穴空间感混响实现计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 将 FDN 混响从短衰减改为 4-6 秒巨大洞穴空间感效果

**Architecture:** 调整 FDN 延迟线长度（100-250ms）、提高反馈系数（0.96）、加强阻尼防止金属音

**Tech Stack:** ESP32, ESP-IDF, C

---

## 文件结构

| 文件 | 责任 |
|------|------|
| `components/presets/src/presets.c` | 延迟线长度、反馈系数、wet/dry 比例 |
| `components/fdn_reverb/src/fdn_reverb.c` | 阻尼系数、后延迟参数 |

---

### Task 1: 更新预设参数（延迟线长度、反馈、混合比例）

**Files:**
- Modify: `components/presets/src/presets.c:3-6`

- [ ] **Step 1: 更新 delay_lengths 为质数序列**

修改 `components/presets/src/presets.c`：

```c
#include "presets.h"

static const reverb_params_t preset = {
    .delay_lengths = {4423, 5297, 6173, 7057, 7919, 8821, 9697, 11027},
    .feedback = 0.96f,
    .wet_dry = 0.50f
};

const reverb_params_t* presets_get(void) {
    return &preset;
}
```

- [ ] **Step 2: 提交更改**

```bash
git add components/presets/src/presets.c
git commit -m "feat: extend delay lines to 100-250ms with prime lengths, increase feedback to 0.96"
```

---

### Task 2: 更新阻尼系数防止金属音

**Files:**
- Modify: `components/fdn_reverb/src/fdn_reverb.c:5-9`

- [ ] **Step 1: 更新宏定义**

修改 `components/fdn_reverb/src/fdn_reverb.c` 头部宏定义：

```c
#include "fdn_reverb.h"
#include "presets.h"
#include <stdlib.h>

#define FDN_LINES 8
#define DAMPING_FACTOR 0.85f
#define FB_DAMPING_FACTOR 0.90f
#define POST_DELAY_LEN 13229
#define POST_DAMP 0.6f
```

- [ ] **Step 2: 更新反馈阻尼状态变量**

在现有 `fb_damp_l` 和 `fb_damp_r` 变量下方添加（位置约 line 18-19）：

```c
static float fb_damp_l[FDN_LINES];
static float fb_damp_r[FDN_LINES];
```

这些变量已存在，无需修改。

- [ ] **Step 3: 更新反馈环路阻尼系数**

修改 `fdn_process_stereo` 函数中的反馈阻尼调用（约 line 89-90）：

将：
```c
float l_fb = lpf(l_fb_raw, &fb_damp_l[j], DAMPING_FACTOR);
float r_fb = lpf(r_fb_raw, &fb_damp_r[j], DAMPING_FACTOR);
```

改为：
```c
float l_fb = lpf(l_fb_raw, &fb_damp_l[j], FB_DAMPING_FACTOR);
float r_fb = lpf(r_fb_raw, &fb_damp_r[j], FB_DAMPING_FACTOR);
```

- [ ] **Step 4: 更新后延迟反馈系数**

修改后延迟写入部分（约 line 105-106），将反馈系数从 0.4 提高到 0.5：

将：
```c
post_delay_l[post_pos_l] = l_wet_raw + post_l * 0.4f;
post_delay_r[post_pos_r] = r_wet_raw + post_r * 0.4f;
```

改为：
```c
post_delay_l[post_pos_l] = l_wet_raw + post_l * 0.5f;
post_delay_r[post_pos_r] = r_wet_raw + post_r * 0.5f;
```

- [ ] **Step 5: 更新后延迟输出混合系数**

修改后延迟输出混合部分（约 line 110-111），将混合系数从 0.35 调整到匹配新反馈：

将：
```c
float l_wet = l_wet_raw + post_l * 0.35f;
float r_wet = r_wet_raw + post_r * 0.35f;
```

改为：
```c
float l_wet = l_wet_raw + post_l * 0.45f;
float r_wet = r_wet_raw + post_r * 0.45f;
```

- [ ] **Step 6: 提交更改**

```bash
git add components/fdn_reverb/src/fdn_reverb.c
git commit -m "feat: increase damping to prevent metallic ringing, extend post delay to 300ms"
```

---

### Task 3: 构建并烧录测试

**Files:**
- 无文件修改

- [ ] **Step 1: 构建项目**

```bash
idf.py build
```

Expected: 构建成功，无编译错误

- [ ] **Step 2: 烧录到 ESP32**

```bash
idf.py -p (PORT) flash
```

Expected: 烧录成功（PORT 替换为实际串口设备，如 /dev/ttyUSB0）

- [ ] **Step 3: 监听输出并验证**

```bash
idf.py -p (PORT) monitor
```

Expected: 看到 "ES8388 OK" 和 "Running..." 日志

- [ ] **Step 4: 音频测试验证**

通过音频输入测试混响效果：
- 播放短促音（如拍手、敲击）
- 观察衰减时间是否约 4-6 秒
- 检查是否有金属音/振铃
- 确认早期反射平滑融合到尾音

---

### Task 4: 参数微调（如需要）

**Files:**
- Modify: `components/fdn_reverb/src/fdn_reverb.c` 或 `components/presets/src/presets.c`

- [ ] **Step 1: 根据测试结果调整**

如果出现金属音：提高 `FB_DAMPING_FACTOR`（如 0.92-0.95）
如果衰减太短：提高 `feedback`（如 0.97-0.98）
如果衰减太长：降低 `feedback`（如 0.94-0.95）

- [ ] **Step 2: 提交最终调整**

```bash
git add components/fdn_reverb/src/fdn_reverb.c components/presets/src/presets.c
git commit -m "fix: fine-tune reverb parameters based on testing"
```

---

## 成功标准

- [ ] 构建成功无错误
- [ ] 烧录成功
- [ ] 衰减时间约 4-6 秒
- [ ] 无金属音/振铃
- [ ] 早期反射平滑融合