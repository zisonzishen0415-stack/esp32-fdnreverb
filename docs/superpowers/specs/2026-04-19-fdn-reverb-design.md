# ESP32 LyraT 4.3 混响效果器设计文档

## 概述

基于ESP32 LyraT 4.3开发板的实时混响效果器，使用FDN（Feedback Delay Network）算法，支持三种预设混响效果，通过板载按键切换。

## 硬件平台

- **开发板**: ESP32 LyraT 4.3
- **音频编解码**: ES8388 (I2C控制, I2S数据传输)
- **输入**: 板载麦克风或Line-in
- **输出**: 耳机接口或板载扬声器
- **控制**: 3个板载按键 + LED指示

## 音频规格

| 参数 | 值 |
|------|-----|
| 采样率 | 44.1 kHz |
| 位深 | 16-bit |
| 声道 | 立体声 |
| 缓冲 | 双缓冲，每帧512样本 |

## 系统架构

```
┌─────────────────────────────────────────────────────────┐
│                      FreeRTOS 任务                       │
├──────────────────┬──────────────────┬──────────────────┤
│  audio_task      │  process_task    │  input_task      │
│  (优先级: 高)     │  (优先级: 中)     │  (优先级: 低)     │
│                  │                  │                  │
│  I2S RX → BufA   │  BufA → FDN      │  按键检测        │
│  BufB → I2S TX   │  → BufB          │  预设切换        │
└──────────────────┴──────────────────┴──────────────────┘
                           │
                    ┌──────┴──────┐
                    │  共享资源    │
                    │  - Buffer A │
                    │  - Buffer B  │
                    │  - 当前预设  │
                    │  - 互斥锁    │
                    └─────────────┘
```

## 模块设计

### 1. 音频驱动模块 (`components/audio_driver`)

**职责**: ES8388初始化与I2S配置

**接口**:
```c
esp_err_t audio_driver_init(void);
esp_err_t audio_driver_start(void);
esp_err_t audio_driver_read(int16_t *data, size_t samples);
esp_err_t audio_driver_write(int16_t *data, size_t samples);
```

**实现要点**:
- I2C配置ES8388寄存器（采样率、位深、增益）
- I2S驱动配置DMA双缓冲
- 输入增益：0dB（可根据需求调整）
- 输出音量：-6dB（防止削波）

### 2. FDN混响算法 (`components/fdn_reverb`)

**职责**: 实时混响处理

**接口**:
```c
typedef enum {
    REVERB_ROOM,    // 房间混响
    REVERB_PLATE,   // 板式混响
    REVERB_HALL     // 大厅混响
} reverb_preset_t;

esp_err_t fdn_init(reverb_preset_t preset);
void fdn_process(int16_t *input, int16_t *output, size_t samples);
void fdn_set_preset(reverb_preset_t preset);
```

**算法参数**:

| 预设 | 延迟时间范围 | 反馈系数 | 特点 |
|------|-------------|---------|------|
| 房间 | 20-50 ms | 0.35 | 紧凑、温暖 |
| 板式 | 30-80 ms | 0.55 | 明亮、密集 |
| 大厅 | 60-120 ms | 0.78 | 宽广、深远 |

**延迟线分配**（6条，按质数样本数）:
```
房间: [929, 1151, 1409, 1619, 1861, 2063]
板式: [1657, 2053, 2521, 2903, 3313, 3677]
大厅: [2969, 3677, 4523, 5209, 5927, 6577]
```

**反馈矩阵**: 简化为Householder反射
```c
// 单一系数矩阵，无需矩阵乘法
for (int i = 0; i < 6; i++) {
    feedback = 0.5 * (sum - delay_out[i]);
}
```

**混合比例**: wet=70%, dry=30%

### 3. 预设管理 (`components/presets`)

**职责**: 管理三种混响预设参数

**接口**:
```c
typedef struct {
    uint16_t delay_lengths[6];
    float feedback;
    float wet_dry;
} reverb_params_t;

const reverb_params_t* presets_get(reverb_preset_t preset);
```

### 4. 输入处理 (`components/input_handler`)

**职责**: 按键检测与预设切换

**接口**:
```c
esp_err_t input_init(void);
reverb_preset_t input_get_current_preset(void);
bool input_check_switch(void);  // 非阻塞检测
```

**实现要点**:
- GPIO配置：3个按键，上拉输入
- 软件去抖：20ms延时确认
- LED反馈：切换时短闪(100ms)

**按键映射**:
- KEY1 (GPIO): 房间混响
- KEY2 (GPIO): 板式混响
- KEY3 (GPIO): 大厅混响

### 5. 主程序 (`main/main.c`)

**职责**: 任务创建与协调

**任务配置**:
| 任务 | 栈大小 | 优先级 | 核心 |
|------|--------|--------|------|
| audio_task | 4096 | 10 | 0 |
| process_task | 8192 | 8 | 1 |
| input_task | 2048 | 5 | 0 |

**流程**:
1. 初始化各模块
2. 创建三个任务
3. 启动调度器

## 数据流

```
麦克风/Line-in
     │
     ▼
  ES8388 ADC
     │
     ▼
  I2S RX DMA → Buffer A (512样本)
     │
     ▼ (指针交换)
     │
  FDN处理 (Buffer A → Buffer B)
     │
     ▼ (指针交换)
     │
  I2S TX DMA ← Buffer B
     │
     ▼
  ES8388 DAC
     │
     ▼
  耳机/扬声器
```

## 目录结构

```
fdnreverb/
├── CMakeLists.txt
├── sdkconfig.defaults
├── main/
│   ├── CMakeLists.txt
│   └── main.c
└── components/
    ├── audio_driver/
    │   ├── CMakeLists.txt
    │   ├── include/audio_driver.h
    │   └── src/audio_driver.c
    ├── fdn_reverb/
    │   ├── CMakeLists.txt
    │   ├── include/fdn_reverb.h
    │   └── src/fdn_reverb.c
    ├── presets/
    │   ├── CMakeLists.txt
    │   ├── include/presets.h
    │   └── src/presets.c
    └── input_handler/
        ├── CMakeLists.txt
        ├── include/input_handler.h
        └── src/input_handler.c
```

## 依赖

- ESP-IDF v5.0+
- FreeRTOS (ESP-IDF内置)
- 驱动: I2S, I2C, GPIO

## 性能估算

- **CPU负载**: ~40-50% (单核处理FDN)
- **内存占用**:
  - 延迟线缓冲: ~30KB
  - DMA缓冲: ~4KB
  - 任务栈: ~14KB
  - 总计: ~50KB (ESP32有520KB SRAM，足够)

## 错误处理

- I2S/I2C初始化失败：打印错误日志，LED常亮报警
- 内存分配失败：打印错误日志，停止运行
- 按键检测异常：忽略本次检测，继续运行