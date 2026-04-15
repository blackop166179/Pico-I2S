# 24-bit Audio Support

The Pico I2S Audio Library now supports full 24-bit audio processing for professional-grade audio applications.

## What's New

### Supported 24-bit Formats
- `I2S_AUDIO_FORMAT_24BIT_STEREO` - 24-bit stereo (2 channels, 3 bytes per sample)
- `I2S_AUDIO_FORMAT_24BIT_MONO` - 24-bit mono (1 channel, 3 bytes per sample)

### 24-bit Packing Formats

I2S devices can represent 24-bit samples in different ways:

#### Left-Aligned (xxxxxx00)
- Sample occupies bits 31-8 of a 32-bit word
- Least significant byte is zero-padded
- Common with many I2S DACs and ADCs
