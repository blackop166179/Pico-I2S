#include "pico/stdlib.h"
#include "pico_i2s.hpp"
#include <cstdio>
#include <cstring>

using namespace PicoI2S;

/**
 * @file live_audio_passthrough.cpp
 * @brief Live Audio Input/Output Passthrough Example
 * 
 * This example demonstrates real-time audio processing with:
 * - Simultaneous input and output on I2S devices
 * - Low-latency audio passthrough
 * - Real-time effects processing (simple gain boost)
 * 
 * HARDWARE SETUP:
 * ├─ Input Device (Microphone):
 * │  ├─ GPIO0: BCLK (Bit Clock)
 * │  ├─ GPIO1: LRCLK (Left/Right Clock)
 * │  └─ GPIO2: DIN (Data In)
 * │
 * └─ Output Device (Speaker):
 *    ├─ GPIO5: BCLK (Bit Clock)
 *    ├─ GPIO6: LRCLK (Left/Right Clock)
 *    └─ GPIO8: DOUT (Data Out)
 */

// ============================================================================
// Configuration
// ============================================================================

// Low latency configuration for real-time processing
constexpr uint32_t SAMPLE_RATE = 48000;
constexpr uint16_t CHUNK_SIZE_BITS = 768;  // 32 samples at 24-bit stereo = 0.67ms
constexpr AudioFormat AUDIO_FORMAT = AudioFormat::I2S_24BIT_STEREO;
constexpr BitPacking24Bit BIT_PACK = BitPacking24Bit::LEFT_ALIGNED;

// Temporary buffer for 24-bit to 32-bit conversion
thread_local int32_t g_temp_buffer[256];

// ============================================================================
// Statistics and Monitoring
// ============================================================================

struct AudioStats {
    uint32_t chunks_processed = 0;
    uint32_t samples_processed = 0;
    uint32_t peak_input_level = 0;
    uint32_t peak_output_level = 0;
    uint32_t buffer_underruns = 0;
    uint32_t buffer_overruns = 0;
};

static AudioStats stats;

// ============================================================================
// Audio Processing Effects
// ============================================================================

/**
 * @brief Simple gain effect
 * @param chunk Audio chunk to process
 * @param gain_db Gain in decibels (6dB = 2x volume)
 */
void applyGain(AudioChunk& chunk, float gain_db) {
    // Convert dB to linear gain: gain = 10^(dB/20)
    float gain_linear = powf(10.0f, gain_db / 20.0f);
    
    // Convert 24-bit to 32-bit
    Convert24Bit::bufferTo32bit(
        chunk.data_24.data(),
        g_temp_buffer,
        chunk.sample_count,
        BIT_PACK
    );
    
    // Apply gain with saturation
    for (uint16_t i = 0; i < chunk.sample_count; ++i) {
        int32_t sample = (int32_t)(g_temp_buffer[i] * gain_linear);
        
        // Soft clipping to prevent harsh distortion
        if (sample > 0x7FFFFF) {
            sample = 0x7FFFFF;
        } else if (sample < -0x800000) {
            sample = -0x800000;
        }
        
        g_temp_buffer[i] = sample;
    }
    
    // Convert back to 24-bit
    Convert24Bit::bufferFrom32bit(
        g_temp_buffer,
        chunk.data_24.data(),
        chunk.sample_count,
        BIT_PACK
    );
}

/**
 * @brief Simple high-pass filter (removes low frequencies)
 * Useful for removing DC offset and rumble
 */
void applyHighPassFilter(AudioChunk& chunk) {
    // Simple first-order high-pass filter
    // y[n] = alpha * (y[n-1] + x[n] - x[n-1])
    
    static int32_t prev_input[2] = {0, 0};  // Previous sample per channel
    static int32_t prev_output[2] = {0, 0}; // Previous output per channel
    
    const float alpha = 0.95f;  // Filter coefficient (higher = more aggressive)
    
    Convert24Bit::bufferTo32bit(
        chunk.data_24.data(),
        g_temp_buffer,
        chunk.sample_count,
        BIT_PACK
    );
    
    for (uint16_t i = 0; i < chunk.sample_count; i += 2) {  // Process stereo pairs
        // Left channel
        int32_t input_l = g_temp_buffer[i];
        int32_t output_l = (int32_t)(alpha * (prev_output[0] + input_l - prev_input[0]));
        g_temp_buffer[i] = output_l;
        prev_input[0] = input_l;
        prev_output[0] = output_l;
        
        // Right channel
        int32_t input_r = g_temp_buffer[i + 1];
        int32_t output_r = (int32_t)(alpha * (prev_output[1] + input_r - prev_input[1]));
        g_temp_buffer[i + 1] = output_r;
        prev_input[1] = input_r;
        prev_output[1] = output_r;
    }
    
    Convert24Bit::bufferFrom32bit(
        g_temp_buffer,
        chunk.data_24.data(),
        chunk.sample_count,
        BIT_PACK
    );
}

/**
 * @brief Monitor peak levels for metering
 */
void updatePeakLevels(const AudioChunk& chunk) {
    for (uint16_t i = 0; i < chunk.sample_count; ++i) {
        int32_t sample = Convert24Bit::to32bit(
            &chunk.data_24[i * 3],
            BIT_PACK
        );
        
        uint32_t abs_sample = (sample > 0) ? sample : -sample;
        if (abs_sample > stats.peak_input_level) {
            stats.peak_input_level = abs_sample;
        }
    }
}

// ============================================================================
// Main Processing Loop
// ============================================================================

int main() {
    stdio_init_all();
    sleep_ms(1000);
    
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║   Live Audio Passthrough Example       ║\n");
    printf("║   Real-time Input/Output Processing    ║\n");
    printf("╚════════════════════════════════════════╝\n");
    printf("\n");
    
    // ========================================================================
    // Initialize I2S System
    // ========================================================================
    
    I2SAudioSystem& audio_system = I2SAudioSystem::getInstance();
    if (audio_system.initialize() < 0) {
        printf("ERROR: Failed to initialize I2S system\n");
        return 1;
    }
    printf("✓ I2S system initialized\n");
    
    // ========================================================================
    // Configure Input Device (Microphone)
    // ========================================================================
    
    I2SConfig input_config{
        .device_id = 0,
        .mode = I2SMode::MASTER,
        .sample_rate = SAMPLE_RATE,
        .format = AUDIO_FORMAT,
        .pack_format = BIT_PACK,
        .gpio_bclk = 0,
        .gpio_lrclk = 1,
        .gpio_din = 2,
        .gpio_dout = 3,
        .gpio_mclk = 4,
        .pio_instance = pio0,
        .pio_sm = 0,
        .chunk_size_bits = CHUNK_SIZE_BITS,
        .chunk_size_bytes = CHUNK_SIZE_BITS / 8,
        .dma_config = {
            .channel = 0,
            .dreq = DREQ_PIO0_RX0,
            .irq_enabled = true,
        },
    };
    
    I2SDevice* input_device = audio_system.createDevice(input_config);
    if (!input_device) {
        printf("ERROR: Failed to create input device\n");
        return 1;
    }
    printf("✓ Input device created (Microphone)\n");
    
    // ========================================================================
    // Configure Output Device (Speaker)
    // ========================================================================
    
    I2SConfig output_config{
        .device_id = 1,
        .mode = I2SMode::SLAVE,  // Slave to input clock
        .sample_rate = SAMPLE_RATE,
        .format = AUDIO_FORMAT,
        .pack_format = BIT_PACK,
        .gpio_bclk = 5,
        .gpio_lrclk = 6,
        .gpio_din = 7,
        .gpio_dout = 8,
        .gpio_mclk = 9,
        .pio_instance = pio1,
        .pio_sm = 0,
        .chunk_size_bits = CHUNK_SIZE_BITS,
        .chunk_size_bytes = CHUNK_SIZE_BITS / 8,
        .dma_config = {
            .channel = 1,
            .dreq = DREQ_PIO1_TX0,
            .irq_enabled = true,
        },
    };
    
    I2SDevice* output_device = audio_system.createDevice(output_config);
    if (!output_device) {
        printf("ERROR: Failed to create output device\n");
        return 1;
    }
    printf("✓ Output device created (Speaker)\n");
    
    // ========================================================================
    // Start Devices
    // ========================================================================
    
    if (input_device->start() < 0 || output_device->start() < 0) {
        printf("ERROR: Failed to start devices\n");
        return 1;
    }
    printf("✓ Both devices started\n\n");
    
    // ========================================================================
    // Print Configuration
    // ========================================================================
    
    printf("Configuration:\n");
    printf("├─ Sample Rate: %u Hz\n", SAMPLE_RATE);
    printf("├─ Format: 24-bit Stereo\n");
    printf("├─ Chunk Size: %u bits (%.2f ms latency)\n",
           CHUNK_SIZE_BITS,
           (float)(CHUNK_SIZE_BITS / 24 / 2) / SAMPLE_RATE * 1000);
    printf("├─ Input: GPIO0(BCLK), GPIO1(LRCLK), GPIO2(DIN)\n");
    printf("├─ Output: GPIO5(BCLK), GPIO6(LRCLK), GPIO8(DOUT)\n");
    printf("└─ Processing: Real-time gain + high-pass filter\n\n");
    
    printf("Starting live audio passthrough... (Press Ctrl+C to stop)\n");
    printf("Monitoring: Input levels, output levels, buffer status\n\n");
    
    // ========================================================================
    // Main Audio Loop
    // ========================================================================
    
    AudioChunk input_chunk;
    input_chunk.initialize(CHUNK_SIZE_BITS / 24 / 2, AUDIO_FORMAT);
    
    AudioChunk output_chunk;
    output_chunk.initialize(CHUNK_SIZE_BITS / 24 / 2, AUDIO_FORMAT);
    
    uint32_t start_time = time_us_32();
    uint32_t last_status_time = 0;
    float processing_time_max = 0.0f;
    
    while (true) {
        uint32_t loop_start = time_us_32();
        
        // ====================================================================
        // STEP 1: Read audio chunk from input device
        // ====================================================================
        
        if (input_device->readChunk(input_chunk) < 0) {
            printf("ERROR: Failed to read input chunk\n");
            break;
        }
        
        // ====================================================================
        // STEP 2: Process audio (effects)
        // ====================================================================
        
        // Monitor input levels
        updatePeakLevels(input_chunk);
        
        // Apply effects
        applyHighPassFilter(input_chunk);  // Remove DC/rumble
        applyGain(input_chunk, 6.0f);      // Boost by 6dB (2x volume)
        
        // ====================================================================
        // STEP 3: Write processed audio to output device
        // ====================================================================
        
        output_chunk = input_chunk;  // Copy processed chunk
        
        if (output_device->writeChunk(output_chunk) < 0) {
            stats.buffer_overruns++;
        }
        
        // ====================================================================
        // STEP 4: Update statistics
        // ====================================================================
        
        stats.chunks_processed++;
        stats.samples_processed += input_chunk.sample_count;
        
        uint32_t loop_end = time_us_32();
        float processing_time_ms = (loop_end - loop_start) / 1000.0f;
        if (processing_time_ms > processing_time_max) {
            processing_time_max = processing_time_ms;
        }
        
        // ====================================================================
        // STEP 5: Print status every 2 seconds
        // ====================================================================
        
        if ((time_us_32() - last_status_time) > 2000000) {
            uint32_t elapsed_sec = (time_us_32() - start_time) / 1000000;
            
            printf("\r[%02u:%02u] Chunks: %u | Samples: %u | Peak: 0x%06x | "
                   "Time: %.2f ms | Status: %s",
                   elapsed_sec / 60, elapsed_sec % 60,
                   stats.chunks_processed,
                   stats.samples_processed,
                   stats.peak_input_level,
                   processing_time_max,
                   "OK");
            
            fflush(stdout);
            last_status_time = time_us_32();
            processing_time_max = 0.0f;
        }
        
        // Tiny sleep to prevent CPU hogging
        sleep_us(100);
    }
    
    printf("\n\n");
    
    // ========================================================================
    // Shutdown
    // ========================================================================
    
    printf("╔════════════════════════════════════════╗\n");
    printf("║         Processing Complete            ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    printf("Final Statistics:\n");
    printf("├─ Total Chunks: %u\n", stats.chunks_processed);
    printf("├─ Total Samples: %u\n", stats.samples_processed);
    printf("├─ Peak Input Level: 0x%06x\n", stats.peak_input_level);
    printf("├─ Buffer Overruns: %u\n", stats.buffer_overruns);
    printf("└─ Buffer Underruns: %u\n", stats.buffer_underruns);
    
    input_device->stop();
    output_device->stop();
    audio_system.shutdown();
    
    printf("\n✓ Live audio passthrough complete\n");
    return 0;
}