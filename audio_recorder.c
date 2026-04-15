#include "pico/stdlib.h"
#include "pico/binary_info.h"
#include "hardware/uart.h"
#include "pico_i2s_audio.h"
#include <stdio.h>

#define UART_ID uart0
#define UART_TX_PIN 0
#define UART_RX_PIN 1

// Audio statistics
typedef struct {
    uint32_t total_bytes_recorded;
    uint32_t total_chunks;
    uint32_t peak_level;
} audio_stats_t;

static audio_stats_t stats = {0};

void on_audio_chunk_ready(audio_chunk_t *chunk) {
    stats.total_chunks++;
    stats.total_bytes_recorded += chunk->data_size_bytes;
    
    // Find peak level
    for (uint i = 0; i < chunk->sample_count; i++) {
        uint32_t level = chunk->data[i] > 0 ? chunk->data[i] : -chunk->data[i];
        if (level > stats.peak_level) {
            stats.peak_level = level;
        }
    }
}

int main(void) {
    // Initialize UART
    stdio_init_all();
    uart_init(UART_ID, 115200);
    gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);
    
    sleep_ms(1000);
    printf("\n=== Pico I2S Audio Recorder ===\n");
    
    // Initialize I2S system
    i2s_audio_system_t *audio_sys = i2s_audio_init();
    if (!audio_sys) {
        printf("ERROR: Failed to initialize I2S system\n");
        return 1;
    }
    
    // Configure I2S device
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
        .chunk_size_bits = 512,
        .dma_config = {
            .dreq = DREQ_PIO0_RX0,
            .irq_enabled = true,
        },
        .on_chunk_ready = on_audio_chunk_ready,
        .on_error = NULL,
    };
    
    // Create device
    i2s_device_t *device = i2s_device_create(audio_sys, 0, &config);
    if (!device) {
        printf("ERROR: Failed to create I2S device\n");
        return 1;
    }
    
    // Print device info
    i2s_print_device_info(device);
    
    // Start recording
    if (i2s_device_start(device) < 0) {
        printf("ERROR: Failed to start I2S device\n");
        return 1;
    }
    
    printf("\nRecording... (Press Ctrl+C to stop)\n");
    printf("Sample Rate: %u Hz\n", device->config.sample_rate);
    printf("Chunk Size: %u bits\n", device->config.chunk_size_bits);
    
    // Record for 30 seconds
    audio_chunk_t *chunk = i2s_chunk_create(256, I2S_AUDIO_FORMAT_16BIT_STEREO);
    
    uint32_t start_time = time_us_32();
    uint32_t last_status = 0;
    
    while ((time_us_32() - start_time) < 30000000) {  // 30 seconds
        if (i2s_read_chunk(device, chunk) == 0) {
            // Process audio data here
            if ((time_us_32() - last_status) > 5000000) {  // Every 5 seconds
                printf("Recorded: %u bytes, Peak Level: %u, Chunks: %u\n",
                       stats.total_bytes_recorded,
                       stats.peak_level,
                       stats.total_chunks);
                last_status = time_us_32();
            }
        }
        sleep_ms(1);
    }
    
    // Stop and print final stats
    i2s_device_stop(device);
    
    printf("\n=== Recording Complete ===\n");
    printf("Total Bytes Recorded: %u\n", stats.total_bytes_recorded);
    printf("Total Chunks: %u\n", stats.total_chunks);
    printf("Peak Level: %u\n", stats.peak_level);
    printf("Duration: 30 seconds\n");
    
    i2s_audio_print_system_status(audio_sys);
    
    // Cleanup
    i2s_chunk_destroy(chunk);
    i2s_audio_deinit(audio_sys);
    
    printf("\nRecorder stopped.\n");
    return 0;
}