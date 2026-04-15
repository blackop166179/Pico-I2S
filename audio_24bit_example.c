#include "pico/stdlib.h"
#include "pico_i2s_audio.h"
#include <stdio.h>

int main(void) {
    stdio_init_all();
    sleep_ms(1000);
    
    printf("\n=== Pico I2S 24-bit Audio Example ===\n");
    
    // Initialize system
    i2s_audio_system_t *audio_sys = i2s_audio_init();
    if (!audio_sys) {
        printf("ERROR: Failed to init I2S system\n");
        return 1;
    }
    
    // Example 1: 24-bit Stereo at 48kHz
    printf("\n--- Example 1: 24-bit Stereo at 48 kHz ---\n");
    
    i2s_config_t config_24bit_stereo = {
        .device_id = 0,
        .mode = I2S_MODE_MASTER,
        .sample_rate = 48000,
        .format = I2S_AUDIO_FORMAT_24BIT_STEREO,
        .pack_format = I2S_24BIT_PACK_LEFT_ALIGNED,
        .gpio_bclk = 0,
        .gpio_lrclk = 1,
        .gpio_din = 2,
        .gpio_dout = 3,
        .gpio_mclk = 4,
        .pio_instance = pio0,
        .pio_sm = 0,
        .chunk_size_bits = 768,  // 768 bits = 32 samples of 24-bit stereo
        .dma_config = {
            .dreq = DREQ_PIO0_RX0,
            .irq_enabled = true,
        },
    };
    
    i2s_device_t *device1 = i2s_device_create(audio_sys, 0, &config_24bit_stereo);
    if (device1) {
        i2s_print_device_info(device1);
        i2s_device_start(device1);
        
        // Create 24-bit chunk
        audio_chunk_t *chunk_24bit = i2s_chunk_create(32, I2S_AUDIO_FORMAT_24BIT_STEREO);
        
        // Read some audio
        printf("Reading 24-bit audio...\n");
        for (int i = 0; i < 10; i++) {
            if (i2s_read_chunk(device1, chunk_24bit) == 0) {
                printf("Chunk %u: %u samples, %u bytes\n",
                       chunk_24bit->chunk_id,
                       chunk_24bit->sample_count,
                       chunk_24bit->data_size_bytes);
            }
            sleep_ms(5);
        }
        
        i2s_chunk_destroy(chunk_24bit);
        i2s_device_stop(device1);
    }
    
    // Example 2: 24-bit Mono at 16kHz
    printf("\n--- Example 2: 24-bit Mono at 16 kHz ---\n");
    
    i2s_config_t config_24bit_mono = {
        .device_id = 1,
        .mode = I2S_MODE_MASTER,
        .sample_rate = 16000,
        .format = I2S_AUDIO_FORMAT_24BIT_MONO,
        .pack_format = I2S_24BIT_PACK_RIGHT_ALIGNED,
        .gpio_bclk = 5,
        .gpio_lrclk = 6,
        .gpio_din = 7,
        .gpio_dout = 8,
        .gpio_mclk = 9,
        .pio_instance = pio1,
        .pio_sm = 0,
        .chunk_size_bits = 576,  // 576 bits = 24 samples of 24-bit mono
        .dma_config = {
            .dreq = DREQ_PIO1_RX0,
            .irq_enabled = true,
        },
    };
    
    i2s_device_t *device2 = i2s_device_create(audio_sys, 1, &config_24bit_mono);
    if (device2) {
        i2s_print_device_info(device2);
        i2s_device_start(device2);
        
        // Create 24-bit mono chunk
        audio_chunk_t *chunk_mono = i2s_chunk_create(24, I2S_AUDIO_FORMAT_24BIT_MONO);
        
        printf("Reading 24-bit mono audio...\n");
        for (int i = 0; i < 10; i++) {
            if (i2s_read_chunk(device2, chunk_mono) == 0) {
                printf("Chunk %u: %u samples, %u bytes\n",
                       chunk_mono->chunk_id,
                       chunk_mono->sample_count,
                       chunk_mono->data_size_bytes);
                
                // Example: Convert 24-bit to 32-bit for processing
                int32_t temp_32bit[24];
                i2s_convert_24bit_to_32bit(chunk_mono->data.data_24, temp_32bit, 
                                          chunk_mono->sample_count,
                                          I2S_24BIT_PACK_RIGHT_ALIGNED);
                
                printf("  Converted to 32-bit for processing\n");
            }
            sleep_ms(5);
        }
        
        i2s_chunk_destroy(chunk_mono);
        i2s_device_stop(device2);
    }
    
    // Print system status
    i2s_audio_print_system_status(audio_sys);
    
    // Cleanup
    i2s_audio_deinit(audio_sys);
    
    printf("\nExample complete.\n");
    return 0;
}