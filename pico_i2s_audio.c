#include "pico_i2s_audio.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// ============================================================================
// Global State
// ============================================================================

static i2s_audio_system_t *g_audio_system = NULL;
static const uint AUDIO_BUFFER_SIZE = 2048;

// ============================================================================
// Helper Functions
// ============================================================================

static inline uint get_required_dma_channel(void) {
    for (int i = 0; i < 12; i++) {
        if (!dma_channel_is_busy(i)) {
            return i;
        }
    }
    return -1;
}

// Updated to handle 24-bit
static inline uint get_bit_depth_bytes(i2s_audio_format_t format) {
    switch (format) {
        case I2S_AUDIO_FORMAT_16BIT_STEREO:
        case I2S_AUDIO_FORMAT_16BIT_MONO:
            return 2;
        case I2S_AUDIO_FORMAT_24BIT_STEREO:
        case I2S_AUDIO_FORMAT_24BIT_MONO:
            return 3;  // 24-bit = 3 bytes
        case I2S_AUDIO_FORMAT_32BIT_STEREO:
        case I2S_AUDIO_FORMAT_32BIT_MONO:
            return 4;
        default:
            return 2;
    }
}

static inline uint get_channel_count(i2s_audio_format_t format) {
    switch (format) {
        case I2S_AUDIO_FORMAT_16BIT_STEREO:
        case I2S_AUDIO_FORMAT_24BIT_STEREO:
        case I2S_AUDIO_FORMAT_32BIT_STEREO:
            return 2;
        case I2S_AUDIO_FORMAT_16BIT_MONO:
        case I2S_AUDIO_FORMAT_24BIT_MONO:
        case I2S_AUDIO_FORMAT_32BIT_MONO:
            return 1;
        default:
            return 2;
    }
}

static inline bool is_24bit_format(i2s_audio_format_t format) {
    return (format == I2S_AUDIO_FORMAT_24BIT_STEREO || 
            format == I2S_AUDIO_FORMAT_24BIT_MONO);
}

// ============================================================================
// 24-bit Conversion Functions
// ============================================================================

// Convert 24-bit sample to 32-bit signed integer
// Handles both left-aligned (xxxxxx00) and right-aligned (00xxxxxx) formats
int32_t i2s_sample_24bit_to_32bit(uint8_t *sample_24, i2s_24bit_pack_format_t format) {
    if (!sample_24) return 0;
    
    int32_t result = 0;
    
    if (format == I2S_24BIT_PACK_LEFT_ALIGNED) {
        // Left-aligned: xxxxxx00 (sample occupies bits 31-8)
        result = ((int32_t)sample_24[0] << 24) |
                 ((int32_t)sample_24[1] << 16) |
                 ((int32_t)sample_24[2] << 8);
    } else {
        // Right-aligned: 00xxxxxx (sample occupies bits 23-0)
        result = ((int32_t)sample_24[0] << 16) |
                 ((int32_t)sample_24[1] << 8) |
                 ((int32_t)sample_24[2]);
        
        // Sign-extend if MSB is set
        if (result & 0x800000) {
            result |= 0xFF000000;
        }
    }
    
    return result;
}

// Convert 32-bit signed integer to 24-bit sample
void i2s_sample_32bit_to_24bit(int32_t sample_32, uint8_t *out_24, i2s_24bit_pack_format_t format) {
    if (!out_24) return;
    
    if (format == I2S_24BIT_PACK_LEFT_ALIGNED) {
        // Left-aligned: shift right by 8 bits
        out_24[0] = (uint8_t)((sample_32 >> 24) & 0xFF);
        out_24[1] = (uint8_t)((sample_32 >> 16) & 0xFF);
        out_24[2] = (uint8_t)((sample_32 >> 8) & 0xFF);
    } else {
        // Right-aligned: keep lower 24 bits
        out_24[0] = (uint8_t)((sample_32 >> 16) & 0xFF);
        out_24[1] = (uint8_t)((sample_32 >> 8) & 0xFF);
        out_24[2] = (uint8_t)(sample_32 & 0xFF);
    }
}

// Batch convert 24-bit buffer to 32-bit
int i2s_convert_24bit_to_32bit(uint8_t *in_data_24, int32_t *out_data_32, 
                                uint16_t sample_count, i2s_24bit_pack_format_t format) {
    if (!in_data_24 || !out_data_32 || sample_count == 0) return -1;
    
    for (uint16_t i = 0; i < sample_count; i++) {
        out_data_32[i] = i2s_sample_24bit_to_32bit(&in_data_24[i * 3], format);
    }
    
    return sample_count;
}

// Batch convert 32-bit buffer to 24-bit
int i2s_convert_32bit_to_24bit(int32_t *in_data_32, uint8_t *out_data_24, 
                                uint16_t sample_count, i2s_24bit_pack_format_t format) {
    if (!in_data_32 || !out_data_24 || sample_count == 0) return -1;
    
    for (uint16_t i = 0; i < sample_count; i++) {
        i2s_sample_32bit_to_24bit(in_data_32[i], &out_data_24[i * 3], format);
    }
    
    return sample_count;
}

static void dma_handler(void) {
    for (uint i = 0; i < g_audio_system->active_device_count; i++) {
        i2s_device_t *dev = &g_audio_system->devices[i];
        if (!dev->is_initialized) continue;
        
        uint ch = dev->config.dma_config.dma_channel;
        if (dma_get_irq0_status() & (1 << ch)) {
            dma_hw->ints0 = 1 << ch;
            
            if (dev->config.on_chunk_ready) {
                dev->config.on_chunk_ready(&dev->current_chunk);
            }
            
            dev->chunk_counter++;
        }
    }
}

// ============================================================================
// System Initialization
// ============================================================================

i2s_audio_system_t* i2s_audio_init(void) {
    if (g_audio_system) {
        printf("I2S Audio System already initialized\n");
        return g_audio_system;
    }
    
    g_audio_system = (i2s_audio_system_t *)malloc(sizeof(i2s_audio_system_t));
    if (!g_audio_system) {
        printf("Failed to allocate I2S audio system\n");
        return NULL;
    }
    
    memset(g_audio_system, 0, sizeof(i2s_audio_system_t));
    
    dma_set_irq0_channel_mask_enabled(0xFFFF, true);
    irq_set_exclusive_handler(DMA_IRQ_0, dma_handler);
    irq_set_enabled(DMA_IRQ_0, true);
    
    printf("I2S Audio System initialized\n");
    return g_audio_system;
}

void i2s_audio_deinit(i2s_audio_system_t *system) {
    if (!system) return;
    
    for (uint i = 0; i < system->active_device_count; i++) {
        i2s_device_t *dev = &system->devices[i];
        if (dev->is_running) {
            i2s_device_stop(dev);
        }
        
        // Free buffers based on format
        if (is_24bit_format(dev->config.format)) {
            if (dev->rx_buffer.data_24) free(dev->rx_buffer.data_24);
            if (dev->tx_buffer.data_24) free(dev->tx_buffer.data_24);
            if (dev->current_chunk.data.data_24) free(dev->current_chunk.data.data_24);
        } else {
            if (dev->rx_buffer.data_32) free(dev->rx_buffer.data_32);
            if (dev->tx_buffer.data_32) free(dev->tx_buffer.data_32);
            if (dev->current_chunk.data.data_32) free(dev->current_chunk.data.data_32);
        }
    }
    
    irq_set_enabled(DMA_IRQ_0, false);
    free(system);
    g_audio_system = NULL;
}

// ============================================================================
// Device Management
// ============================================================================

i2s_device_t* i2s_device_create(
    i2s_audio_system_t *system,
    uint device_id,
    const i2s_config_t *config) {
    
    if (!system || device_id >= MAX_I2S_DEVICES) {
        return NULL;
    }
    
    if (system->active_device_count >= MAX_I2S_DEVICES) {
        printf("Maximum I2S devices reached\n");
        return NULL;
    }
    
    i2s_device_t *dev = &system->devices[system->active_device_count];
    
    memcpy(&dev->config, config, sizeof(i2s_config_t));
    dev->device_id = device_id;
    dev->is_initialized = false;
    dev->is_running = false;
    
    dev->buffer_size = AUDIO_BUFFER_SIZE;
    
    bool is_24bit = is_24bit_format(config->format);
    
    if (is_24bit) {
        // Allocate 24-bit buffers (3 bytes per sample)
        dev->rx_buffer.data_24 = (uint8_t *)malloc(dev->buffer_size * 3);
        dev->tx_buffer.data_24 = (uint8_t *)malloc(dev->buffer_size * 3);
        
        if (!dev->rx_buffer.data_24 || !dev->tx_buffer.data_24) {
            printf("Failed to allocate 24-bit I2S buffers\n");
            free(dev->rx_buffer.data_24);
            free(dev->tx_buffer.data_24);
            return NULL;
        }
        
        uint16_t chunk_samples = config->chunk_size_bits / 24;
        dev->current_chunk.data.data_24 = (uint8_t *)malloc(chunk_samples * 3);
        if (!dev->current_chunk.data.data_24) {
            printf("Failed to allocate 24-bit chunk buffer\n");
            return NULL;
        }
    } else {
        // Allocate 32-bit buffers
        dev->rx_buffer.data_32 = (int32_t *)malloc(dev->buffer_size * sizeof(int32_t));
        dev->tx_buffer.data_32 = (int32_t *)malloc(dev->buffer_size * sizeof(int32_t));
        
        if (!dev->rx_buffer.data_32 || !dev->tx_buffer.data_32) {
            printf("Failed to allocate I2S buffers\n");
            free(dev->rx_buffer.data_32);
            free(dev->tx_buffer.data_32);
            return NULL;
        }
        
        uint16_t chunk_samples = config->chunk_size_bits / 16;
        dev->current_chunk.data.data_32 = (int32_t *)malloc(chunk_samples * sizeof(int32_t));
        if (!dev->current_chunk.data.data_32) {
            printf("Failed to allocate chunk buffer\n");
            return NULL;
        }
    }
    
    dev->current_chunk.is_24bit = is_24bit;
    dev->current_chunk.sample_count = config->chunk_size_bits / get_bit_depth_bytes(config->format);
    dev->current_chunk.bit_depth = config->format;
    dev->current_chunk.data_size_bytes = (dev->current_chunk.sample_count * get_bit_depth_bytes(config->format));
    dev->samples_in_chunk = 0;
    
    uint dma_ch = get_required_dma_channel();
    if (dma_ch == (uint)-1) {
        printf("No available DMA channels\n");
        return NULL;
    }
    dev->config.dma_config.dma_channel = dma_ch;
    
    gpio_init(config->gpio_bclk);
    gpio_init(config->gpio_lrclk);
    gpio_init(config->gpio_din);
    gpio_init(config->gpio_dout);
    if (config->gpio_mclk < 32) {
        gpio_init(config->gpio_mclk);
    }
    
    dev->is_initialized = true;
    dev->total_samples_processed = 0;
    dev->dropped_chunks = 0;
    
    system->active_device_count++;
    
    const char *format_str = "";
    switch (config->format) {
        case I2S_AUDIO_FORMAT_16BIT_STEREO: format_str = "16-bit Stereo"; break;
        case I2S_AUDIO_FORMAT_24BIT_STEREO: format_str = "24-bit Stereo"; break;
        case I2S_AUDIO_FORMAT_32BIT_STEREO: format_str = "32-bit Stereo"; break;
        case I2S_AUDIO_FORMAT_16BIT_MONO: format_str = "16-bit Mono"; break;
        case I2S_AUDIO_FORMAT_24BIT_MONO: format_str = "24-bit Mono"; break;
        case I2S_AUDIO_FORMAT_32BIT_MONO: format_str = "32-bit Mono"; break;
    }
    
    printf("I2S Device %u created (Rate: %uHz, Format: %s, Chunk: %u bits)\n",
           device_id, config->sample_rate, format_str, config->chunk_size_bits);
    
    return dev;
}

int i2s_device_start(i2s_device_t *device) {
    if (!device || !device->is_initialized) {
        return -1;
    }
    
    if (device->is_running) {
        return 0;
    }
    
    dma_channel_config dma_cfg = dma_channel_get_default_config(device->config.dma_config.dma_channel);
    channel_config_set_transfer_data_size(&dma_cfg, DMA_SIZE_32);
    channel_config_set_dreq(&dma_cfg, device->config.dma_config.dreq);
    
    if (is_24bit_format(device->config.format)) {
        dma_channel_configure(
            device->config.dma_config.dma_channel,
            &dma_cfg,
            device->rx_buffer.data_24,
            device->rx_buffer.data_24,
            device->buffer_size * 3,
            false
        );
    } else {
        dma_channel_configure(
            device->config.dma_config.dma_channel,
            &dma_cfg,
            device->rx_buffer.data_32,
            device->rx_buffer.data_32,
            device->buffer_size,
            false
        );
    }
    
    device->is_running = true;
    printf("I2S Device %u started\n", device->device_id);
    
    return 0;
}

int i2s_device_stop(i2s_device_t *device) {
    if (!device) return -1;
    
    if (!device->is_running) return 0;
    
    dma_channel_abort(device->config.dma_config.dma_channel);
    device->is_running = false;
    
    printf("I2S Device %u stopped\n", device->device_id);
    return 0;
}

void i2s_device_destroy(i2s_audio_system_t *system, uint device_id) {
    if (!system) return;
    
    for (uint i = 0; i < system->active_device_count; i++) {
        i2s_device_t *dev = &system->devices[i];
        if (dev->device_id == device_id) {
            if (dev->is_running) {
                i2s_device_stop(dev);
            }
            
            if (is_24bit_format(dev->config.format)) {
                if (dev->rx_buffer.data_24) free(dev->rx_buffer.data_24);
                if (dev->tx_buffer.data_24) free(dev->tx_buffer.data_24);
                if (dev->current_chunk.data.data_24) free(dev->current_chunk.data.data_24);
            } else {
                if (dev->rx_buffer.data_32) free(dev->rx_buffer.data_32);
                if (dev->tx_buffer.data_32) free(dev->tx_buffer.data_32);
                if (dev->current_chunk.data.data_32) free(dev->current_chunk.data.data_32);
            }
            
            for (uint j = i; j < system->active_device_count - 1; j++) {
                memcpy(&system->devices[j], &system->devices[j + 1], sizeof(i2s_device_t));
            }
            system->active_device_count--;
            printf("I2S Device %u destroyed\n", device_id);
            return;
        }
    }
}

// ============================================================================
// Data Transfer
// ============================================================================

int i2s_read_chunk(i2s_device_t *device, audio_chunk_t *out_chunk) {
    if (!device || !out_chunk || !device->is_running) {
        return -1;
    }
    
    if (is_24bit_format(device->config.format)) {
        memcpy(out_chunk->data.data_24, device->current_chunk.data.data_24,
               device->current_chunk.data_size_bytes);
    } else {
        memcpy(out_chunk->data.data_32, device->current_chunk.data.data_32,
               device->current_chunk.data_size_bytes);
    }
    
    out_chunk->sample_count = device->current_chunk.sample_count;
    out_chunk->bit_depth = device->current_chunk.bit_depth;
    out_chunk->chunk_id = device->chunk_counter;
    out_chunk->timestamp_us = time_us_32();
    out_chunk->data_size_bytes = device->current_chunk.data_size_bytes;
    out_chunk->is_24bit = device->current_chunk.is_24bit;
    
    device->total_samples_processed += out_chunk->sample_count;
    
    return 0;
}

int i2s_write_chunk(i2s_device_t *device, const audio_chunk_t *chunk) {
    if (!device || !chunk || !device->is_running) {
        return -1;
    }
    
    if (chunk->data_size_bytes > device->buffer_size * (is_24bit_format(device->config.format) ? 3 : 4)) {
        device->dropped_chunks++;
        return -2;
    }
    
    if (is_24bit_format(device->config.format)) {
        memcpy(device->tx_buffer.data_24, chunk->data.data_24, chunk->data_size_bytes);
    } else {
        memcpy(device->tx_buffer.data_32, chunk->data.data_32, chunk->data_size_bytes);
    }
    
    device->total_samples_processed += chunk->sample_count;
    
    return 0;
}

int i2s_get_chunk_count(i2s_device_t *device) {
    if (!device) return -1;
    return (int)device->chunk_counter;
}

// ============================================================================
// Configuration
// ============================================================================

int i2s_set_sample_rate(i2s_device_t *device, uint sample_rate) {
    if (!device || sample_rate < MIN_SAMPLE_RATE || sample_rate > MAX_SAMPLE_RATE) {
        return -1;
    }
    
    device->config.sample_rate = sample_rate;
    return 0;
}

int i2s_set_chunk_size(i2s_device_t *device, uint16_t bits) {
    if (!device || bits < 24 || bits > 4096) {
        return -1;
    }
    
    device->config.chunk_size_bits = bits;
    device->config.chunk_size_bytes = bits / 8;
    
    return 0;
}

int i2s_get_chunk_size(i2s_device_t *device) {
    if (!device) return -1;
    return device->config.chunk_size_bits;
}

// ============================================================================
// Chunk Management
// ============================================================================

audio_chunk_t* i2s_chunk_create(uint16_t sample_count, uint16_t bit_depth) {
    audio_chunk_t *chunk = (audio_chunk_t *)malloc(sizeof(audio_chunk_t));
    if (!chunk) return NULL;
    
    bool is_24bit = (bit_depth == I2S_AUDIO_FORMAT_24BIT_STEREO || 
                     bit_depth == I2S_AUDIO_FORMAT_24BIT_MONO);
    
    if (is_24bit) {
        chunk->data.data_24 = (uint8_t *)malloc(sample_count * 3);
        if (!chunk->data.data_24) {
            free(chunk);
            return NULL;
        }
    } else {
        chunk->data.data_32 = (int32_t *)malloc(sample_count * sizeof(int32_t));
        if (!chunk->data.data_32) {
            free(chunk);
            return NULL;
        }
    }
    
    chunk->sample_count = sample_count;
    chunk->bit_depth = bit_depth;
    chunk->is_24bit = is_24bit;
    chunk->data_size_bytes = sample_count * get_bit_depth_bytes(bit_depth);
    chunk->chunk_id = 0;
    chunk->timestamp_us = 0;
    
    return chunk;
}

void i2s_chunk_destroy(audio_chunk_t *chunk) {
    if (!chunk) return;
    if (chunk->is_24bit) {
        if (chunk->data.data_24) free(chunk->data.data_24);
    } else {
        if (chunk->data.data_32) free(chunk->data.data_32);
    }
    free(chunk);
}

void i2s_chunk_pack(audio_chunk_t *chunk, void *data, uint16_t count) {
    if (!chunk || !data) return;
    
    uint16_t copy_count = (count < chunk->sample_count) ? count : chunk->sample_count;
    
    if (chunk->is_24bit) {
        memcpy(chunk->data.data_24, data, copy_count * 3);
    } else {
        memcpy(chunk->data.data_32, data, copy_count * sizeof(int32_t));
    }
    chunk->sample_count = copy_count;
}

int i2s_chunk_unpack(audio_chunk_t *chunk, void *out_data) {
    if (!chunk || !out_data) return -1;
    
    if (chunk->is_24bit) {
        memcpy(out_data, chunk->data.data_24, chunk->data_size_bytes);
    } else {
        memcpy(out_data, chunk->data.data_32, chunk->data_size_bytes);
    }
    return chunk->sample_count;
}

// ============================================================================
// Statistics & Debugging
// ============================================================================

void i2s_get_device_stats(i2s_device_t *device, char *out_buffer, uint buffer_len) {
    if (!device || !out_buffer) return;
    
    const char *format_str = "";
    switch (device->config.format) {
        case I2S_AUDIO_FORMAT_16BIT_STEREO: format_str = "16-bit Stereo"; break;
        case I2S_AUDIO_FORMAT_24BIT_STEREO: format_str = "24-bit Stereo"; break;
        case I2S_AUDIO_FORMAT_32BIT_STEREO: format_str = "32-bit Stereo"; break;
        case I2S_AUDIO_FORMAT_16BIT_MONO: format_str = "16-bit Mono"; break;
        case I2S_AUDIO_FORMAT_24BIT_MONO: format_str = "24-bit Mono"; break;
        case I2S_AUDIO_FORMAT_32BIT_MONO: format_str = "32-bit Mono"; break;
    }
    
    snprintf(out_buffer, buffer_len,
             "Device %u Stats:\n"
             "  Status: %s\n"
             "  Format: %s\n"
             "  Sample Rate: %u Hz\n"
             "  Chunk Size: %u bits\n"
             "  Total Samples: %u\n"
             "  Chunks Processed: %u\n"
             "  Dropped Chunks: %u\n",
             device->device_id,
             device->is_running ? "Running" : "Stopped",
             format_str,
             device->config.sample_rate,
             device->config.chunk_size_bits,
             device->total_samples_processed,
             device->chunk_counter,
             device->dropped_chunks);
}

void i2s_print_device_info(i2s_device_t *device) {
    if (!device) return;
    
    const char *format_str = "";
    switch (device->config.format) {
        case I2S_AUDIO_FORMAT_16BIT_STEREO: format_str = "16-bit Stereo"; break;
        case I2S_AUDIO_FORMAT_24BIT_STEREO: format_str = "24-bit Stereo"; break;
        case I2S_AUDIO_FORMAT_32BIT_STEREO: format_str = "32-bit Stereo"; break;
        case I2S_AUDIO_FORMAT_16BIT_MONO: format_str = "16-bit Mono"; break;
        case I2S_AUDIO_FORMAT_24BIT_MONO: format_str = "24-bit Mono"; break;
        case I2S_AUDIO_FORMAT_32BIT_MONO: format_str = "32-bit Mono"; break;
    }
    
    printf("\n=== I2S Device %u Info ===\n", device->device_id);
    printf("Mode: %s\n", device->config.mode == I2S_MODE_MASTER ? "Master" : "Slave");
    printf("Format: %s\n", format_str);
    printf("Sample Rate: %u Hz\n", device->config.sample_rate);
    printf("Chunk Size: %u bits (%u bytes)\n", 
           device->config.chunk_size_bits, 
           device->config.chunk_size_bytes);
    printf("GPIO Config:\n");
    printf("  BCLK: %u\n", device->config.gpio_bclk);
    printf("  LRCLK: %u\n", device->config.gpio_lrclk);
    printf("  DIN: %u\n", device->config.gpio_din);
    printf("  DOUT: %u\n", device->config.gpio_dout);
    printf("DMA Channel: %u\n", device->config.dma_config.dma_channel);
    printf("Status: %s\n", device->is_running ? "Running" : "Stopped");
}

void i2s_audio_print_system_status(i2s_audio_system_t *system) {
    if (!system) return;
    
    printf("\n=== I2S Audio System Status ===\n");
    printf("Active Devices: %u/%u\n", system->active_device_count, MAX_I2S_DEVICES);
    
    for (uint i = 0; i < system->active_device_count; i++) {
        char stats_buffer[512];
        i2s_get_device_stats(&system->devices[i], stats_buffer, sizeof(stats_buffer));
        printf("%s", stats_buffer);
    }
}