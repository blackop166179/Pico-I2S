#ifndef PICO_I2S_AUDIO_H
#define PICO_I2S_AUDIO_H

#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/clocks.h"

// ============================================================================
// Data Types and Constants
// ============================================================================

#define MAX_I2S_DEVICES 4
#define DEFAULT_CHUNK_SIZE 256
#define MAX_SAMPLE_RATE 48000
#define MIN_SAMPLE_RATE 8000

// I2S Audio Formats
typedef enum {
    I2S_AUDIO_FORMAT_16BIT_STEREO = 0,
    I2S_AUDIO_FORMAT_32BIT_STEREO = 1,
    I2S_AUDIO_FORMAT_16BIT_MONO = 2,
    I2S_AUDIO_FORMAT_32BIT_MONO = 3,
} i2s_audio_format_t;

// I2S Device Modes
typedef enum {
    I2S_MODE_MASTER = 0,
    I2S_MODE_SLAVE = 1,
} i2s_mode_t;

// Audio chunk structure for efficient data transmission
typedef struct {
    uint16_t chunk_id;
    uint16_t sample_count;
    uint16_t bit_depth;
    uint32_t timestamp_us;
    int32_t *data;
    uint16_t data_size_bytes;
} audio_chunk_t;

// DMA Configuration
typedef struct {
    uint dma_channel;
    uint dreq;
    bool irq_enabled;
} dma_config_t;

// I2S Device Configuration
typedef struct {
    uint device_id;
    i2s_mode_t mode;
    uint sample_rate;
    i2s_audio_format_t format;
    
    // GPIO Configuration
    uint gpio_bclk;      // Bit clock
    uint gpio_lrclk;     // Left/Right clock (WS)
    uint gpio_din;       // Data in
    uint gpio_dout;      // Data out
    uint gpio_mclk;      // Master clock (optional)
    
    // PIO Configuration
    PIO pio_instance;
    uint pio_sm;         // State machine number
    
    // DMA Configuration
    dma_config_t dma_config;
    
    // Chunk configuration
    uint16_t chunk_size_bits;
    uint16_t chunk_size_bytes;
    
    // Callbacks
    void (*on_chunk_ready)(audio_chunk_t *chunk);
    void (*on_error)(uint error_code);
} i2s_config_t;

// I2S Device Handle
typedef struct {
    uint device_id;
    i2s_config_t config;
    
    // State
    bool is_initialized;
    bool is_running;
    
    // Buffers
    int32_t *rx_buffer;
    int32_t *tx_buffer;
    uint32_t buffer_size;
    
    // Chunk management
    audio_chunk_t current_chunk;
    uint32_t chunk_counter;
    uint16_t samples_in_chunk;
    
    // Statistics
    uint32_t total_samples_processed;
    uint32_t dropped_chunks;
} i2s_device_t;

// Global Device Array
typedef struct {
    i2s_device_t devices[MAX_I2S_DEVICES];
    uint active_device_count;
} i2s_audio_system_t;

// ============================================================================
// Function Declarations
// ============================================================================

// System Initialization
i2s_audio_system_t* i2s_audio_init(void);
void i2s_audio_deinit(i2s_audio_system_t *system);

// Device Management
i2s_device_t* i2s_device_create(
    i2s_audio_system_t *system,
    uint device_id,
    const i2s_config_t *config
);

int i2s_device_start(i2s_device_t *device);
int i2s_device_stop(i2s_device_t *device);
void i2s_device_destroy(i2s_audio_system_t *system, uint device_id);

// Data Transfer
int i2s_read_chunk(i2s_device_t *device, audio_chunk_t *out_chunk);
int i2s_write_chunk(i2s_device_t *device, const audio_chunk_t *chunk);
int i2s_get_chunk_count(i2s_device_t *device);

// Configuration
int i2s_set_sample_rate(i2s_device_t *device, uint sample_rate);
int i2s_set_chunk_size(i2s_device_t *device, uint16_t bits);
int i2s_get_chunk_size(i2s_device_t *device);

// Chunk Management
audio_chunk_t* i2s_chunk_create(uint16_t sample_count, uint16_t bit_depth);
void i2s_chunk_destroy(audio_chunk_t *chunk);
void i2s_chunk_pack(audio_chunk_t *chunk, int32_t *data, uint16_t count);
int i2s_chunk_unpack(audio_chunk_t *chunk, int32_t *out_data);

// Statistics & Debugging
void i2s_get_device_stats(i2s_device_t *device, char *out_buffer, uint buffer_len);
void i2s_print_device_info(i2s_device_t *device);
void i2s_audio_print_system_status(i2s_audio_system_t *system);

#endif // PICO_I2S_AUDIO_H