# Pico I2S Audio Library

A comprehensive I2S audio library for Raspberry Pi Pico with support for multiple devices, variable-size data chunking, and live audio processing. This library provides a professional-grade solution for handling I2S audio streams on the RP2040 microcontroller.

## Features

- ✅ **Multi-Device Support**: Control up to 4 I2S devices simultaneously
- ✅ **Variable Chunk Sizing**: Optimize data transmission with configurable chunk sizes (16-4096 bits)
- ✅ **DMA Integration**: Hardware-accelerated data transfers with interrupt support
- ✅ **Multiple Audio Formats**: Support for 16-bit/32-bit mono and stereo
- ✅ **Live Audio Processing**: Real-time audio stream handling with callbacks
- ✅ **Master/Slave Modes**: Flexible I2S role configuration
- ✅ **Comprehensive Statistics**: Built-in performance monitoring and debugging
- ✅ **Easy API**: Simple, intuitive function interface

## Prerequisites

### Hardware
- Raspberry Pi Pico or compatible RP2040 board
- I2S Audio Device(s) (e.g., INMP441, ICS43434, MAX98357A)
- Breadboard and jumper wires

### Software
- [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk)
- CMake 3.12 or later
- GCC ARM toolchain
- Python 3 (for build tools)

## Installation

### 1. Clone the Pico SDK

```bash
cd ~
git clone https://github.com/raspberrypi/pico-sdk.git
cd pico-sdk
git submodule update --init
```

### 2. Install ARM Toolchain

**Ubuntu/Debian:**
```bash
sudo apt update
sudo apt install -y cmake gcc-arm-none-eabi libnewlib-arm-none-eabi build-essential python3
```

**macOS:**
```bash
brew install cmake arm-none-eabi-gcc
```

**Windows:**
Download and install from [GNU Arm Embedded Toolchain](https://developer.arm.com/tools-and-software/open-source-software/developer-tools/gnu-toolchain/gnu-rm)

### 3. Clone the I2S Audio Library

```bash
git clone https://github.com/blackop166179/pico-i2s-audio-library.git
cd pico-i2s-audio-library
```

### 4. Build the Library

```bash
mkdir build
cd build
export PICO_SDK_PATH=~/pico-sdk
cmake ..
make
```

## Hardware Setup

### Typical I2S Device Connections

```
Pico GPIO Configuration (Default):
┌─────────────────────────────┐
│   Raspberry Pi Pico         │
│                             │
│  GPIO0  ────────> BCLK      │
│  GPIO1  ────────> LRCLK     │
│  GPIO2  <────────  DIN      │
│  GPIO3  ────────> DOUT      │
│  GPIO4  ────────> MCLK      │
│  GND    ────────> GND       │
│  3V3    ────────> VDD       │
└─────────────────────────────┘
        │
        │
   ┌────▼──────────┐
   │  I2S Device   │
   │  (INMP441)    │
   └───────────────┘
```

### Wiring Example (INMP441 Microphone)

| Pico Pin | Function | I2S Device Pin |
|----------|----------|----------------|
| GPIO0    | BCLK     | SCK            |
| GPIO1    | LRCLK    | WS             |
| GPIO2    | DIN      | SD             |
| GPIO4    | MCLK     | L/R (pull to GND for right, or VDD for left) |
| 3V3      | Power    | VDD            |
| GND      | Ground   | GND            |

## Usage Guide

### Basic Example: Single Device Audio Input

```c
#include "pico/stdlib.h"
#include "pico_i2s_audio.h"

int main(void) {
    stdio_init_all();
    sleep_ms(1000);
    
    // Initialize I2S system
    i2s_audio_system_t *audio_sys = i2s_audio_init();
    if (!audio_sys) {
        printf("Failed to init I2S system\n");
        return 1;
    }
    
    // Configure device
    i2s_config_t config = {
        .device_id = 0,
        .mode = I2S_MODE_MASTER,
        .sample_rate = 16000,
        .format = I2S_AUDIO_FORMAT_16BIT_STEREO,
        .gpio_bclk = 0,
        .gpio_lrclk = 1,
        .gpio_din = 2,
        .gpio_dout = 3,
        .gpio_mclk = 4,
        .pio_instance = pio0,
        .pio_sm = 0,
        .chunk_size_bits = 512,  // 512 bits per chunk
        .dma_config = {
            .dreq = DREQ_PIO0_RX0,
            .irq_enabled = true,
        },
        .on_chunk_ready = NULL,
        .on_error = NULL,
    };
    
    // Create and start device
    i2s_device_t *device = i2s_device_create(audio_sys, 0, &config);
    if (!device) {
        printf("Failed to create I2S device\n");
        return 1;
    }
    
    if (i2s_device_start(device) < 0) {
        printf("Failed to start I2S device\n");
        return 1;
    }
    
    printf("I2S device started, receiving audio...\n");
    
    // Read audio chunks
    audio_chunk_t chunk;
    chunk.data = (int32_t *)malloc(512 * sizeof(int32_t));
    
    for (int i = 0; i < 100; i++) {
        if (i2s_read_chunk(device, &chunk) == 0) {
            printf("Chunk %u: %u samples at %u us\n",
                   chunk.chunk_id, chunk.sample_count, chunk.timestamp_us);
        }
        sleep_ms(10);
    }
    
    // Cleanup
    i2s_device_stop(device);
    free(chunk.data);
    i2s_audio_deinit(audio_sys);
    
    return 0;
}
```

### Multi-Device Example: Two I2S Audio Inputs

```c
#include "pico/stdlib.h"
#include "pico_i2s_audio.h"

void on_chunk_ready(audio_chunk_t *chunk) {
    printf("Audio chunk ready: ID=%u, Samples=%u\n", 
           chunk->chunk_id, chunk->sample_count);
}

int main(void) {
    stdio_init_all();
    sleep_ms(1000);
    
    // Initialize system
    i2s_audio_system_t *audio_sys = i2s_audio_init();
    
    // Configure first device
    i2s_config_t config1 = {
        .device_id = 0,
        .mode = I2S_MODE_MASTER,
        .sample_rate = 16000,
        .format = I2S_AUDIO_FORMAT_16BIT_STEREO,
        .gpio_bclk = 0,
        .gpio_lrclk = 1,
        .gpio_din = 2,
        .gpio_dout = 3,
        .gpio_mclk = 4,
        .pio_instance = pio0,
        .pio_sm = 0,
        .chunk_size_bits = 256,
        .dma_config = {.dreq = DREQ_PIO0_RX0, .irq_enabled = true},
        .on_chunk_ready = on_chunk_ready,
    };
    
    // Configure second device
    i2s_config_t config2 = {
        .device_id = 1,
        .mode = I2S_MODE_SLAVE,
        .sample_rate = 16000,
        .format = I2S_AUDIO_FORMAT_16BIT_MONO,
        .gpio_bclk = 5,
        .gpio_lrclk = 6,
        .gpio_din = 7,
        .gpio_dout = 8,
        .gpio_mclk = 9,
        .pio_instance = pio1,
        .pio_sm = 0,
        .chunk_size_bits = 512,
        .dma_config = {.dreq = DREQ_PIO1_RX0, .irq_enabled = true},
        .on_chunk_ready = on_chunk_ready,
    };
    
    // Create and start devices
    i2s_device_t *device1 = i2s_device_create(audio_sys, 0, &config1);
    i2s_device_t *device2 = i2s_device_create(audio_sys, 1, &config2);
    
    i2s_device_start(device1);
    i2s_device_start(device2);
    
    printf("Both I2S devices started\n");
    i2s_audio_print_system_status(audio_sys);
    
    // Run for 10 seconds
    sleep_ms(10000);
    
    // Print statistics
    char stats[256];
    i2s_get_device_stats(device1, stats, sizeof(stats));
    printf("%s", stats);
    i2s_get_device_stats(device2, stats, sizeof(stats));
    printf("%s", stats);
    
    // Cleanup
    i2s_device_stop(device1);
    i2s_device_stop(device2);
    i2s_audio_deinit(audio_sys);
    
    return 0;
}
```

### Variable Chunk Sizing Example

```c
#include "pico/stdlib.h"
#include "pico_i2s_audio.h"

int main(void) {
    stdio_init_all();
    i2s_audio_system_t *audio_sys = i2s_audio_init();
    
    i2s_config_t config = {
        .device_id = 0,
        .mode = I2S_MODE_MASTER,
        .sample_rate = 16000,
        .format = I2S_AUDIO_FORMAT_32BIT_STEREO,
        .gpio_bclk = 0,
        .gpio_lrclk = 1,
        .gpio_din = 2,
        .gpio_dout = 3,
        .gpio_mclk = 4,
        .pio_instance = pio0,
        .pio_sm = 0,
        .chunk_size_bits = 1024,  // Start with 1024 bits
        .dma_config = {.dreq = DREQ_PIO0_RX0, .irq_enabled = true},
    };
    
    i2s_device_t *device = i2s_device_create(audio_sys, 0, &config);
    i2s_device_start(device);
    
    printf("Initial chunk size: %d bits\n", i2s_get_chunk_size(device));
    
    // Change chunk size dynamically
    i2s_set_chunk_size(device, 2048);
    printf("Updated chunk size: %d bits\n", i2s_get_chunk_size(device));
    
    // Can be optimized based on bandwidth requirements
    i2s_set_chunk_size(device, 512);  // Smaller chunks for lower latency
    printf("Optimized chunk size: %d bits\n", i2s_get_chunk_size(device));
    
    // ... audio processing ...
    
    i2s_device_stop(device);
    i2s_audio_deinit(audio_sys);
    return 0;
}
```

## API Reference

### Initialization
- `i2s_audio_system_t* i2s_audio_init(void)` - Initialize the I2S audio system
- `void i2s_audio_deinit(i2s_audio_system_t *system)` - Cleanup and deinitialize

### Device Management
- `i2s_device_t* i2s_device_create(...)` - Create an I2S device
- `int i2s_device_start(i2s_device_t *device)` - Start audio streaming
- `int i2s_device_stop(i2s_device_t *device)` - Stop audio streaming
- `void i2s_device_destroy(...)` - Destroy a device

### Data Transfer
- `int i2s_read_chunk(...)` - Read audio chunk
- `int i2s_write_chunk(...)` - Write audio chunk
- `int i2s_get_chunk_count(...)` - Get chunk count

### Configuration
- `int i2s_set_sample_rate(...)` - Set sample rate (8000-48000 Hz)
- `int i2s_set_chunk_size(...)` - Set chunk size (16-4096 bits)
- `int i2s_get_chunk_size(...)` - Get current chunk size

### Debugging
- `void i2s_print_device_info(...)` - Print device information
- `void i2s_audio_print_system_status(...)` - Print system status
- `void i2s_get_device_stats(...)` - Get device statistics

## Performance Notes

- **Latency**: Smaller chunks reduce latency but increase CPU overhead
- **Throughput**: Larger chunks optimize for bandwidth but increase latency
- **DMA**: Hardware DMA reduces CPU load and is recommended for continuous streaming
- **Sample Rates**: 16 kHz is optimal for most audio applications; up to 48 kHz supported

## Troubleshooting

| Issue | Solution |
|-------|----------|
| Device not initializing | Verify GPIO pins are not in use by other peripherals |
| Audio dropout | Increase chunk size or reduce sample rate |
| No audio data | Check I2S device wiring and MCLK frequency |
| DMA errors | Ensure DMA channel is available |

## License

MIT License - See LICENSE file

## Contributing

Contributions welcome! Please submit pull requests or issues.