#ifndef PICO_I2S_HPP  
#define PICO_I2S_HPP  

#include <cstdint>  
#include <vector>  
#include <memory>  
#include <mutex>  

struct AudioChunk {  
    std::vector<uint8_t> data;  
    size_t size;  
    AudioChunk(size_t size) : size(size), data(size) {}  
};  

struct I2SConfig {  
    uint32_t sampleRate;  
    uint8_t bitDepth;  
    uint8_t channels;  
    I2SConfig(uint32_t sr, uint8_t bd, uint8_t ch) : sampleRate(sr), bitDepth(bd), channels(ch) {}  
};  

class I2SDevice {  
public:  
    I2SDevice(const I2SConfig& config) : config(config) { 
        // Initialize I2S hardware  
    }  
    void start() { 
        // Start I2S  
    }  
    void stop() { 
        // Stop I2S  
    }  
    void transmit(const AudioChunk& chunk) {  
        // Transmit audio chunk  
    }  
private:  
    I2SConfig config;  
};  

class I2SAudioSystem {  
public:  
    static I2SAudioSystem& getInstance() {  
        static I2SAudioSystem instance;  
        return instance;  
    }  
    void setI2SDevice(const I2SConfig& config) {  
        device = std::make_unique<I2SDevice>(config);  
        device->start();  
    }  
    void transmitAudio(const AudioChunk& chunk) {  
        if (device) {  
            device->transmit(chunk);  
        }  
    }  
private:  
    I2SAudioSystem() {}  
    std::unique_ptr<I2SDevice> device;  
};  

inline uint32_t convertTo24Bit(const uint8_t* input) {  
    return (static_cast<uint32_t>(input[0]) << 16) |  
           (static_cast<uint32_t>(input[1]) << 8) |  
           static_cast<uint32_t>(input[2]);  
}  

#endif // PICO_I2S_HPP  
