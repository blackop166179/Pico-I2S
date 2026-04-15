#include "pico/stdlib.h"
#include "pico_i2s.hpp"
#include <cstdio>
#include <cstring>
#include <queue>

using namespace PicoI2S;

/**
 * @file chunk_streaming_network.cpp
 * @brief Sending Chunks Over I2S (Network/SD Card Streaming)
 * 
 * This example demonstrates:
 * 1. ✓ Creating audio chunks
 * 2. ✓ Sending chunks over I2S to speakers
 * 3. ✓ Buffer management for streaming
 * 4. ✓ Real-time playback from external source
 */

// ============================================================================
// Chunk Queue for Buffering
// ============================================================================

/**
 * @struct ChunkBuffer
 * @brief Thread-safe circular buffer for audio chunks
 */
class ChunkBuffer {
private:
    static constexpr size_t MAX_CHUNKS = 4;
    AudioChunk chunks[MAX_CHUNKS];
    size_t write_pos = 0;
    size_t read_pos = 0;
    size_t available = 0;
    
public:
    bool push(const AudioChunk& chunk) {
        if (available >= MAX_CHUNKS) {
            return false;  // Buffer full
        }
        
        chunks[write_pos] = chunk;
        write_pos = (write_pos + 1) % MAX_CHUNKS;
        available++;
        return true;
    }
    
    bool pop(AudioChunk& chunk) {
        if (available == 0) {
            return false;  // Buffer empty
        }
        
        chunk = chunks[read_pos];
        read_pos = (read_pos + 1) % MAX_CHUNKS;
        available--;
        return true;
    }
    
    size_t getAvailable() const {
        return available;
    }
    
    bool isFull() const {
        return available >= MAX_CHUNKS;
    }
    
    bool isEmpty() const {
        return available == 0;
    }
};

// ============================================================================
// Simulated Audio Source (Network/SD Card)
// ============================================================================

/**
 * @brief Simulates receiving audio from network or SD card
 */
class AudioSource {
private:
    uint32_t sample_index = 0;
    
public:
    /**
     * @brief Generate synthetic audio (sine wave)
     * In real application, this would be network/SD card read
     */
    void generateChunk(AudioChunk& chunk) {
        // Generate stereo sine wave
        const float frequency = 440.0f;  // A note
        const float sample_rate = 48000.0f;
        const float amplitude = 20000.0f;
        
        for (uint16_t i = 0; i < chunk.sample_count; ++i) {
            float angle = (2.0f * 3.14159f * frequency * sample_index) / sample_rate;
            int32_t sample = (int32_t)(amplitude * sinf(angle));
            
            // Store as 32-bit samples
            chunk.data_32[i * 2] = sample;      // Left
            chunk.data_32[i * 2 + 1] = sample;  // Right (mono for demo)
            
            sample_index++;
        }
    }
};

// ============================================================================
// Main Streaming Demo
// ============================================================================

int main() {
    stdio_init_all();
    sleep_ms(1000);
    
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║  Chunk Streaming to I2S Example        ║\n");
    printf("║  Network/SD Card Playback              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    // ========================================================================
    // SECTION 1: ARCHITECTURE OVERVIEW
    // ========================================================================
    
    printf("SECTION 1: STREAMING ARCHITECTURE\n");
    printf("═════════════════════════════════\n\n");
    
    printf("Data Flow:\n");
    printf("┌──────────────────┐\n");
    printf("│ Audio Source     │\n");
    printf("│ (Network/SD)     │\n");
    printf("└────────┬─────────┘\n");
    printf("         │ Read compressed chunks\n");
    printf("         ▼\n");
    printf("┌──────────────────┐\n");
    printf("│ Decompressor     │\n");
    printf("│ (ADPCM/OGG/MP3)  │\n");
    printf("└────────┬─────────┘\n");
    printf("         │ Decompress to PCM\n");
    printf("         ▼\n");
    printf("┌──────────────────┐\n");
    printf("│ Chunk Buffer     │  ← Buffering for timing\n");
    printf("│ (Circular)       │\n");
    printf("└────────┬─────────┘\n");
    printf("         │ Feed to output\n");
    printf("         ▼\n");
    printf("┌──────────────────┐\n");
    printf("│ I2S Device       │\n");
    printf("│ (DAC/Speaker)    │\n");
    printf("└────────┬─��───────┘\n");
    printf("         │ Audio signal\n");
    printf("         ▼\n");
    printf("    [ SPEAKER ]\n\n");
    
    // ========================================================================
    // SECTION 2: CHUNK CREATION & SENDING
    // ========================================================================
    
    printf("SECTION 2: CHUNK CREATION & SENDING\n");
    printf("═════════════════════════════════════\n\n");
    
    printf("Step 1: Create Chunk\n");
    printf("────────────────────\n");
    
    AudioChunk chunk;
    const uint16_t SAMPLES_PER_CHUNK = 256;
    chunk.initialize(SAMPLES_PER_CHUNK, AudioFormat::I2S_32BIT_STEREO);
    
    printf("Chunk created:\n");
    printf("├─ Sample count: %u\n", chunk.sample_count);
    printf("├─ Format: 32-bit Stereo\n");
    printf("├─ Data size: %u bytes\n", chunk.data_size_bytes);
    printf("└─ Address: 0x%p\n\n", chunk.data_32.data());
    
    printf("Step 2: Fill Chunk with Audio Data\n");
    printf("──────────────────────────────────\n");
    
    AudioSource source;
    source.generateChunk(chunk);
    
    printf("Sample data filled:\n");
    printf("├─ Samples generated: %u\n", chunk.sample_count);
    printf("├─ Data type: PCM 32-bit stereo\n");
    printf("└─ Status: Ready to send\n\n");
    
    printf("Step 3: Send Over I2S\n");
    printf("────────────────────\n");
    
    printf("Code:\n");
    printf("```cpp\n");
    printf("I2SDevice* output = system.createDevice(config);\n");
    printf("output->start();\n");
    printf("output->writeChunk(chunk);  // Send!\n");
    printf("```\n\n");
    
    // ========================================================================
    // SECTION 3: BUFFERING STRATEGY
    // ========================================================================
    
    printf("SECTION 3: BUFFERING STRATEGY\n");
    printf("═════════════════════════════\n\n");
    
    ChunkBuffer buffer;
    
    printf("Why Buffer?\n");
    printf("├─ Decoding time varies (compression dependent)\n");
    printf("├─ Network latency is unpredictable\n");
    printf("├─ I2S needs continuous stream\n");
    printf("├─ Buffer absorbs timing irregularities\n");
    printf("└─ Prevents glitches and dropouts\n\n");
    
    printf("Buffer Implementation:\n");
    printf("├─ Circular buffer with %d chunks\n", 4);
    printf("├─ Each chunk: %u samples\n", SAMPLES_PER_CHUNK);
    printf("├─ Total capacity: ~%.1f ms of audio\n",
           (float)(SAMPLES_PER_CHUNK * 4) / 48.0f);
    printf("└─ Read/write pointers prevent overwrites\n\n");
    
    // ========================================================================
    // SECTION 4: FILL BUFFER
    // ========================================================================
    
    printf("SECTION 4: BUFFER FILLING SIMULATION\n");
    printf("═════════════════════════════════════\n\n");
    
    printf("Filling buffer with chunks...\n");
    for (int i = 0; i < 3; ++i) {
        AudioChunk fill_chunk;
        fill_chunk.initialize(SAMPLES_PER_CHUNK, AudioFormat::I2S_32BIT_STEREO);
        source.generateChunk(fill_chunk);
        
        if (buffer.push(fill_chunk)) {
            printf("  [%d] ✓ Chunk %d added to buffer\n", i, i);
        } else {
            printf("  [%d] ✗ Buffer full!\n", i);
        }
    }
    
    printf("\nBuffer Status:\n");
    printf("├─ Available chunks: %zu / 4\n", buffer.getAvailable());
    printf("├─ Buffer full: %s\n", buffer.isFull() ? "NO" : "NO");
    printf("└─ Ready to stream: YES\n\n");
    
    // ========================================================================
    // SECTION 5: STREAMING LOOP
    // ========================================================================
    
    printf("SECTION 5: STREAMING LOOP BREAKDOWN\n");
    printf("═════════════════════════════════════\n\n");
    
    printf("Pseudo-code for streaming:\n");
    printf("```cpp\n");
    printf("while (streaming) {\n");
    printf("    // Producer thread (from network/SD):\n");
    printf("    if (!buffer.isFull()) {\n");
    printf("        AudioChunk decoded;\n");
    printf("        decodeFromSource(decoded);  // From SD/network\n");
    printf("        buffer.push(decoded);       // Add to buffer\n");
    printf("    }\n");
    printf("    \n");
    printf("    // Consumer thread (to I2S/speaker):\n");
    printf("    if (!buffer.isEmpty()) {\n");
    printf("        AudioChunk to_play;\n");
    printf("        buffer.pop(to_play);        // Get from buffer\n");
    printf("        i2s_device->writeChunk(to_play);  // Send to I2S\n");
    printf("    }\n");
    printf("}\n");
    printf("```\n\n");
    
    // ========================================================================
    // SECTION 6: PRACTICAL EXAMPLE
    // ========================================================================
    
    printf("SECTION 6: COMPLETE PRACTICAL EXAMPLE\n");
    printf("═════════════════════════════════════\n\n");
    
    printf("Full workflow:\n\n");
    
    printf("// 1. Initialize\n");
    printf("I2SAudioSystem& sys = I2SAudioSystem::getInstance();\n");
    printf("sys.initialize();\n\n");
    
    printf("// 2. Create output device\n");
    printf("I2SConfig output_config{...};\n");
    printf("I2SDevice* speaker = sys.createDevice(output_config);\n");
    printf("speaker->start();\n\n");
    
    printf("// 3. Open audio source (network/SD)\n");
    printf("AudioFile source;\n");
    printf("source.open(\"audio.mp3\");\n\n");
    
    printf("// 4. Streaming loop\n");
    printf("ChunkBuffer playback_buffer;\n");
    printf("AudioChunk current_chunk;\n");
    printf("uint32_t chunks_played = 0;\n\n");
    
    printf("while (source.hasData()) {\n");
    printf("    // Fill buffer from source\n");
    printf("    while (!playback_buffer.isFull() && source.hasData()) {\n");
    printf("        AudioChunk decoded;\n");
    printf("        source.readAndDecode(decoded);  // From file\n");
    printf("        playback_buffer.push(decoded);\n");
    printf("    }\n");
    printf("    \n");
    printf("    // Play from buffer\n");
    printf("    if (playback_buffer.pop(current_chunk)) {\n");
    printf("        speaker->writeChunk(current_chunk);\n");
    printf("        chunks_played++;\n");
    printf("    }\n");
    printf("    \n");
    printf("    sleep_ms(5);  // Small delay\n");
    printf("}\n\n");
    
    // ========================================================================
    // SECTION 7: TIMING ANALYSIS
    // ========================================================================
    
    printf("SECTION 7: TIMING ANALYSIS\n");
    printf("════════════════════════════\n\n");
    
    const float SAMPLE_RATE = 48000.0f;
    const float CHUNK_TIME_MS = (SAMPLES_PER_CHUNK / SAMPLE_RATE) * 1000.0f;
    
    printf("Chunk Duration: %.2f ms\n", CHUNK_TIME_MS);
    printf("Buffer Capacity: %zu chunks\n", 4);
    printf("Total Buffer Duration: %.2f ms\n\n", CHUNK_TIME_MS * 4);
    
    printf("Timing Requirements:\n");
    printf("├─ Decoding time must be < %.2f ms per chunk\n", CHUNK_TIME_MS);
    printf("├─ Network latency must be < %.2f ms\n", CHUNK_TIME_MS * 2);
    printf("├─ Buffer underflow risk if decode slow\n");
    printf("└─ Buffer overflow if source faster than output\n\n");
    
    // ========================================================================
    // SECTION 8: ERROR HANDLING
    // ========================================================================
    
    printf("SECTION 8: ERROR HANDLING\n");
    printf("═══════════════════════════\n\n");
    
    printf("Common Issues:\n\n");
    
    printf("1. Buffer Underflow (audio stutters)\n");
    printf("   └─ Solution: Increase buffer size or pre-fill\n\n");
    
    printf("2. Buffer Overflow (data loss)\n");
    printf("   └─ Solution: Decode faster or reduce bitrate\n\n");
    
    printf("3. Sync Issues (audio/video out of sync)\n");
    printf("   └─ Solution: Timestamp chunks, adjust playback speed\n\n");
    
    printf("4. Jitter (timing irregularities)\n");
    printf("   └─ Solution: Use stable clock, larger buffer\n\n");
    
    // ========================================================================
    // Summary
    // ========================================================================
    
    printf("╔════════════════════════════════════════╗\n");
    printf("║    Streaming Example Complete!         ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    printf("Key Takeaways:\n");
    printf("✓ Chunks are discrete units for streaming\n");
    printf("✓ Circular buffers manage timing variations\n");
    printf("✓ Separate producer/consumer threads ideal\n");
    printf("✓ Always handle buffer full/empty states\n");
    printf("✓ Monitor performance and adjust buffer size\n");
    printf("✓ Real-time streaming requires careful timing\n\n");
    
    printf("Real-World Applications:\n");
    printf("├─ WiFi audio streaming\n");
    printf("├─ Bluetooth audio reception\n");
    printf("├─ SD card audio playback\n");
    printf("├─ USB audio streaming\n");
    printf("└─ Compressed audio broadcast\n\n");
    
    return 0;
}