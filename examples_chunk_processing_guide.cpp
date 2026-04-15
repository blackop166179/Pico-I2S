#include "pico/stdlib.h"
#include "pico_i2s.hpp"
#include <cstdio>
#include <cmath>
#include <cstring>

using namespace PicoI2S;

/**
 * @file chunk_processing_guide.cpp
 * @brief Complete Guide to Processing and Editing Audio Chunks
 * 
 * This example demonstrates:
 * 1. ✓ Reading chunks from I2S device
 * 2. ✓ Converting 24-bit to 32-bit for processing
 * 3. ✓ Various audio effects and filters
 * 4. ✓ Sample-by-sample manipulation
 * 5. ✓ Writing chunks back to I2S device
 */

// ============================================================================
// SECTION 1: CHUNK STRUCTURE BREAKDOWN
// ============================================================================

/**
 * @brief Demonstrates chunk structure and memory layout
 */
void demonstrateChunkStructure() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║   CHUNK STRUCTURE BREAKDOWN             ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    // Create a chunk
    AudioChunk chunk;
    chunk.initialize(32, AudioFormat::I2S_24BIT_STEREO);
    
    printf("Chunk Properties:\n");
    printf("├─ chunk_id:          %u (identifier)\n", chunk.chunk_id);
    printf("├─ sample_count:      %u (samples per channel)\n", chunk.sample_count);
    printf("├─ format:            %u (24-bit stereo)\n", static_cast<uint8_t>(chunk.format));
    printf("├─ timestamp_us:      %u (microseconds)\n", chunk.timestamp_us);
    printf("├─ data_size_bytes:   %u (total bytes)\n", chunk.data_size_bytes);
    printf("├─ is_24bit:          %s\n", chunk.is_24bit ? "true" : "false");
    printf("└─ data_24.size():    %zu (allocated size)\n\n", chunk.data_24.size());
    
    // Calculate memory usage
    printf("Memory Layout (24-bit Stereo, 32 samples):\n");
    printf("├─ Per Sample: 3 bytes × 2 channels = 6 bytes\n");
    printf("├─ Per Chunk: 6 bytes × 32 samples = 192 bytes\n");
    printf("└─ Total: 192 bytes\n\n");
    
    // Show byte layout
    printf("Byte Layout for One Stereo Sample:\n");
    printf("├─ Bytes [0-2]: Left Channel (24-bit sample)\n");
    printf("├─ Bytes [3-5]: Right Channel (24-bit sample)\n");
    printf("└─ Pattern repeats for each sample\n\n");
}

// ============================================================================
// SECTION 2: CHUNK READING AND CONVERSION
// ============================================================================

/**
 * @brief Demonstrates reading chunks and converting formats
 */
void demonstrateChunkReading(I2SDevice* device) {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║   READING AND CONVERTING CHUNKS         ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    AudioChunk chunk;
    chunk.initialize(16, AudioFormat::I2S_24BIT_STEREO);
    
    // Read one chunk
    if (device->readChunk(chunk) < 0) {
        printf("ERROR: Failed to read chunk\n");
        return;
    }
    
    printf("Chunk Read Successfully:\n");
    printf("├─ Chunk ID: %u\n", chunk.chunk_id);
    printf("├─ Sample Count: %u\n", chunk.sample_count);
    printf("├─ Timestamp: %u us\n", chunk.timestamp_us);
    printf("└─ Data Size: %u bytes\n\n", chunk.data_size_bytes);
    
    // BREAKDOWN: 24-bit to 32-bit conversion
    printf("BREAKDOWN: 24-bit to 32-bit Conversion\n");
    printf("─────────────────────────────��───────\n\n");
    
    printf("Why convert?\n");
    printf("├─ 24-bit samples are 3 bytes (awkward for 32-bit CPU)\n");
    printf("├─ Converting to 32-bit simplifies math operations\n");
    printf("├─ 32-bit allows headroom for calculations\n");
    printf("└─ Easy to convert back for output\n\n");
    
    // Allocate 32-bit buffer
    int32_t buffer_32[16];
    
    printf("Conversion Process:\n");
    printf("Step 1: Extract three bytes per sample\n");
    printf("  Bytes: [B0][B1][B2] → Combine into 32-bit\n\n");
    
    printf("Step 2: Handle packing format\n");
    printf("  Left-aligned:  B0<<16 | B1<<8 | B2\n");
    printf("  Right-aligned: B0<<16 | B1<<8 | B2\n\n");
    
    // Perform conversion
    Convert24Bit::bufferTo32bit(
        chunk.data_24.data(),
        buffer_32,
        chunk.sample_count,
        BitPacking24Bit::LEFT_ALIGNED
    );
    
    printf("Conversion Complete!\n");
    printf("├─ Input:  %zu bytes (24-bit)\n", chunk.data_24.size());
    printf("├─ Output: %u samples × 4 bytes = %u bytes (32-bit)\n",
           chunk.sample_count, chunk.sample_count * 4);
    printf("└─ Conversion function: Convert24Bit::bufferTo32bit()\n\n");
    
    // Show first few samples
    printf("Sample Data (first 4 samples, left channel):\n");
    for (int i = 0; i < 4; i += 2) {
        printf("  Sample %d: 0x%08x (Left), 0x%08x (Right)\n",
               i/2,
               static_cast<uint32_t>(buffer_32[i]),
               static_cast<uint32_t>(buffer_32[i+1]));
    }
    printf("\n");
}

// ============================================================================
// SECTION 3: SAMPLE-BY-SAMPLE EDITING
// ============================================================================

/**
 * @brief Demonstrates editing individual samples
 */
void demonstrateSampleEditing(int32_t* samples, uint16_t sample_count) {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║   SAMPLE-BY-SAMPLE EDITING             ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    printf("BREAKDOWN: Editing Individual Samples\n");
    printf("──────────────────────────────────────\n\n");
    
    printf("Basic Structure:\n");
    printf("```cpp\n");
    printf("for (uint16_t i = 0; i < sample_count; i += 2) {  // +2 for stereo\n");
    printf("    int32_t left = samples[i];\n");
    printf("    int32_t right = samples[i+1];\n");
    printf("    \n");
    printf("    // Process left and right separately\n");
    printf("    // ...\n");
    printf("}\n");
    printf("```\n\n");
    
    // Example: Clipping/Saturation
    printf("EXAMPLE 1: Hard Clipping (prevents distortion)\n");
    printf("─────────────────────────────────────────────\n\n");
    
    printf("Problem: Samples can exceed maximum value\n");
    printf("Solution: Clip to maximum representable value\n\n");
    
    printf("Code:\n");
    printf("```cpp\n");
    printf("int32_t clipped = samples[i];\n");
    printf("if (clipped > 0x7FFFFF)  clipped = 0x7FFFFF;   // Positive clip\n");
    printf("if (clipped < -0x800000) clipped = -0x800000;  // Negative clip\n");
    printf("samples[i] = clipped;\n");
    printf("```\n\n");
    
    // Example: DC Removal
    printf("EXAMPLE 2: DC Offset Removal\n");
    printf("────────────────────────────\n\n");
    
    printf("Problem: Some microphones have DC bias\n");
    printf("Solution: Calculate mean and subtract\n\n");
    
    int64_t sum = 0;
    for (uint16_t i = 0; i < sample_count; ++i) {
        sum += samples[i];
    }
    int32_t dc_offset = sum / sample_count;
    
    printf("DC Offset detected: 0x%06x\n", dc_offset);
    printf("Removing by subtracting from each sample...\n\n");
    
    for (uint16_t i = 0; i < sample_count; ++i) {
        samples[i] -= dc_offset;
    }
    printf("✓ DC removal complete\n\n");
}

// ============================================================================
// SECTION 4: COMMON AUDIO EFFECTS
// ============================================================================

/**
 * @brief Demonstrates common audio effects
 */
void demonstrateAudioEffects(int32_t* samples, uint16_t sample_count) {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║   COMMON AUDIO EFFECTS                  ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    // ========================================================================
    // Effect 1: Gain/Volume
    // ========================================================================
    printf("EFFECT 1: GAIN (Volume Control)\n");
    printf("───────────────────────────────\n\n");
    
    printf("Purpose: Amplify or attenuate audio\n\n");
    
    printf("Formula: output = input × (10^(dB/20))\n\n");
    
    printf("Code:\n");
    printf("```cpp\n");
    printf("float gain_db = 6.0f;  // 6dB boost\n");
    printf("float gain_linear = powf(10.0f, gain_db / 20.0f);\n");
    printf("\n");
    printf("for (int i = 0; i < sample_count; i++) {\n");
    printf("    int32_t sample = (int32_t)(samples[i] * gain_linear);\n");
    printf("    // Clip to prevent overflow\n");
    printf("    if (sample > 0x7FFFFF) sample = 0x7FFFFF;\n");
    printf("    if (sample < -0x800000) sample = -0x800000;\n");
    printf("    samples[i] = sample;\n");
    printf("}\n");
    printf("```\n\n");
    
    // ========================================================================
    // Effect 2: Echo/Delay
    // ========================================================================
    printf("EFFECT 2: ECHO (Simple Delay)\n");
    printf("──────────────────────────────\n\n");
    
    printf("Purpose: Create echo effect\n\n");
    
    printf("Code:\n");
    printf("```cpp\n");
    printf("static int32_t delay_buffer[1000];  // Delay line\n");
    printf("static int delay_index = 0;\n");
    printf("int delay_samples = 1000;  // Number of samples delay\n");
    printf("float feedback = 0.3f;     // How much echo returns\n");
    printf("\n");
    printf("for (int i = 0; i < sample_count; i++) {\n");
    printf("    int32_t delayed = delay_buffer[delay_index];\n");
    printf("    delay_buffer[delay_index] = samples[i] + (int32_t)(delayed * feedback);\n");
    printf("    samples[i] = samples[i] + delayed;  // Mix dry + wet\n");
    printf("    delay_index = (delay_index + 1) %% delay_samples;\n");
    printf("}\n");
    printf("```\n\n");
    
    // ========================================================================
    // Effect 3: Distortion
    // ========================================================================
    printf("EFFECT 3: DISTORTION (Overdrive)\n");
    printf("─────────────────────────────────\n\n");
    
    printf("Purpose: Add harmonic distortion (like overdriven amp)\n\n");
    
    printf("Code:\n");
    printf("```cpp\n");
    printf("float drive = 2.0f;  // How aggressive\n");
    printf("float saturation = 0.8f;  // Clipping point\n");
    printf("\n");
    printf("for (int i = 0; i < sample_count; i++) {\n");
    printf("    float sample_f = (float)samples[i] / 0x800000;\n");
    printf("    float driven = sample_f * drive;\n");
    printf("    \n");
    printf("    // Soft clipping using tanh\n");
    printf("    float clipped = tanhf(driven / saturation) * saturation;\n");
    printf("    \n");
    printf("    samples[i] = (int32_t)(clipped * 0x800000);\n");
    printf("}\n");
    printf("```\n\n");
    
    // ========================================================================
    // Effect 4: Reverb (Simple Convolution)
    // ========================================================================
    printf("EFFECT 4: REVERB (Room Simulation)\n");
    printf("──────────────────────────────────\n\n");
    
    printf("Purpose: Add spatial ambience\n\n");
    
    printf("Simplified Implementation:\n");
    printf("├─ Use multiple delay lines (taps)\n");
    printf("├─ Each tap at different delay time\n");
    printf("├─ Sum all taps with different gains\n");
    printf("└─ Mix with dry signal\n\n");
}

// ============================================================================
// SECTION 5: COMPLETE PROCESSING PIPELINE
// ============================================================================

/**
 * @brief Shows complete processing pipeline
 */
void demonstrateProcessingPipeline() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║   COMPLETE PROCESSING PIPELINE          ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    printf("STAGE 1: CHUNK ACQUISITION\n");
    printf("──────────────────────────\n");
    printf("device->readChunk(chunk)\n");
    printf("  ↓\n");
    printf("  Chunk acquired with 24-bit data\n\n");
    
    printf("STAGE 2: FORMAT CONVERSION\n");
    printf("──────────────────────────\n");
    printf("Convert24Bit::bufferTo32bit(chunk.data_24, buffer_32, count, format)\n");
    printf("  ↓\n");
    printf("  Now working with easy-to-process 32-bit samples\n\n");
    
    printf("STAGE 3: ANALYSIS (Optional)\n");
    printf("────────────────────────────\n");
    printf("for (i = 0; i < count; i++) {\n");
    printf("    analyze_peak_level(buffer_32[i]);\n");
    printf("    analyze_frequency(buffer_32[i]);\n");
    printf("}\n");
    printf("  ↓\n");
    printf("  Gather statistics about audio\n\n");
    
    printf("STAGE 4: EFFECTS PROCESSING\n");
    printf("───────────────────────────\n");
    printf("applyGain(buffer_32, count, 6.0f);\n");
    printf("applyFilter(buffer_32, count);\n");
    printf("applyReverb(buffer_32, count);\n");
    printf("  ↓\n");
    printf("  Transform audio with effects\n\n");
    
    printf("STAGE 5: FORMAT CONVERSION BACK\n");
    printf("───────────────────────────────\n");
    printf("Convert24Bit::bufferFrom32bit(buffer_32, chunk.data_24, count, format)\n");
    printf("  ↓\n");
    printf("  Back to 24-bit for output\n\n");
    
    printf("STAGE 6: OUTPUT\n");
    printf("───────────────\n");
    printf("device->writeChunk(chunk)\n");
    printf("  ↓\n");
    printf("  Processed audio sent to output device\n\n");
}

// ============================================================================
// SECTION 6: BEST PRACTICES
// ============================================================================

void demonstrateBestPractices() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║   BEST PRACTICES FOR CHUNK PROCESSING   ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    printf("✓ DO:\n");
    printf("  1. Allocate buffers once, reuse them\n");
    printf("  2. Use float for intermediate calculations\n");
    printf("  3. Always clip to prevent overflow\n");
    printf("  4. Process in stereo pairs (L/R)\n");
    printf("  5. Use DMA for transfers\n");
    printf("  6. Monitor processing time\n\n");
    
    printf("✗ DON'T:\n");
    printf("  1. Don't malloc/free in hot path\n");
    printf("  2. Don't use printf in processing loop\n");
    printf("  3. Don't ignore saturation/clipping\n");
    printf("  4. Don't process slower than real-time\n");
    printf("  5. Don't forget to handle DC offset\n");
    printf("  6. Don't mix 24-bit and 32-bit directly\n\n");
    
    printf("Performance Tips:\n");
    printf("├─ Process whole chunks, not individual samples\n");
    printf("├─ Use lookup tables instead of trig functions\n");
    printf("├─ Pre-calculate coefficients\n");
    printf("├─ Minimize floating-point operations\n");
    printf("├─ Use fixed-point arithmetic when possible\n");
    printf("└─ Profile with time measurements\n\n");
}

// ============================================================================
// Main Demo
// ============================================================================

int main() {
    stdio_init_all();
    sleep_ms(1000);
    
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║  AUDIO CHUNK PROCESSING GUIDE           ║\n");
    printf("║  Complete Breakdown & Examples          ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    // Demonstrate chunk structure
    demonstrateChunkStructure();
    sleep_ms(100);
    
    // Show sample editing
    int32_t sample_buffer[32] = {0};
    demonstrateSampleEditing(sample_buffer, 32);
    sleep_ms(100);
    
    // Show effects
    demonstrateAudioEffects(sample_buffer, 32);
    sleep_ms(100);
    
    // Show pipeline
    demonstrateProcessingPipeline();
    sleep_ms(100);
    
    // Show best practices
    demonstrateBestPractices();
    
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║  GUIDE COMPLETE                        ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    printf("Key Takeaways:\n");
    printf("1. Chunks are fixed-size audio blocks\n");
    printf("2. Always convert 24-bit to 32-bit for processing\n");
    printf("3. Process in stereo pairs (L/R channels)\n");
    printf("4. Watch for overflow - always clip!\n");
    printf("5. Keep processing real-time (chunk_time must be > processing_time)\n");
    printf("6. Allocate once, reuse - no malloc in hot path!\n\n");
    
    printf("✓ Guide complete. Ready to process audio!\n");
    return 0;
}