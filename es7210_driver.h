#ifndef ES7210_DRIVER_H
#define ES7210_DRIVER_H

#include <Arduino.h>
#include <Wire.h>

// ES7210 I2C Address
#define ES7210_ADDR 0x40

// ES7210 Register Addresses
#define ES7210_RESET_REG00          0x00
#define ES7210_CLOCK_OFF_REG01      0x01
#define ES7210_MAINCLK_REG02        0x02
#define ES7210_MASTER_CLK_REG03     0x03
#define ES7210_LRCK_DIVH_REG04      0x04
#define ES7210_LRCK_DIVL_REG05      0x05
#define ES7210_POWER_DOWN_REG06     0x06
#define ES7210_OSR_REG07            0x07
#define ES7210_MODE_CONFIG_REG08    0x08
#define ES7210_SDP_INTERFACE1_REG11 0x11
#define ES7210_SDP_INTERFACE2_REG12 0x12
#define ES7210_ADC_AUTOMUTE_REG13   0x13
#define ES7210_ADC1_DIRECT_DB_REG1B 0x1B
#define ES7210_ADC2_DIRECT_DB_REG1C 0x1C
#define ES7210_ADC3_DIRECT_DB_REG1D 0x1D
#define ES7210_ADC4_DIRECT_DB_REG1E 0x1E
#define ES7210_ADC34_HPF2_REG20     0x20
#define ES7210_ADC34_HPF1_REG21     0x21
#define ES7210_ADC12_HPF1_REG22     0x22
#define ES7210_ADC12_HPF2_REG23     0x23
#define ES7210_ANALOG_REG40         0x40
#define ES7210_MICBIAS_REG41        0x41
#define ES7210_MIC1_GAIN_REG43      0x43
#define ES7210_MIC2_GAIN_REG44      0x44
#define ES7210_MIC3_GAIN_REG45      0x45
#define ES7210_MIC4_GAIN_REG46      0x46
#define ES7210_MIC1_LP_REG47        0x47
#define ES7210_MIC2_LP_REG48        0x48
#define ES7210_MIC3_LP_REG49        0x49
#define ES7210_MIC4_LP_REG4A        0x4A
#define ES7210_MIC12_PDN_REG4B      0x4B
#define ES7210_MIC34_PDN_REG4C      0x4C

// Mic Gain values
#define ES7210_MIC_GAIN_0DB   0
#define ES7210_MIC_GAIN_30DB  10

class ES7210 {
public:
    ES7210(uint8_t addr = ES7210_ADDR) : _addr(addr), _initialized(false) {}

    bool begin(TwoWire* wire = &Wire) {
        _wire = wire;
        
        Serial.println("[ES7210] Testing I2C communication...");
        _wire->beginTransmission(_addr);
        uint8_t error = _wire->endTransmission();
        
        if (error != 0) {
            Serial.printf("[ES7210] Device not found at 0x%02X (error: %d)\n", _addr, error);
            return false;
        }

        Serial.println("[ES7210] Device found, initializing...");
        
        // Software reset
        writeReg(ES7210_RESET_REG00, 0xFF);
        delay(10);
        writeReg(ES7210_RESET_REG00, 0x00);
        delay(10);

        // Configure for 48kHz, I2S, TDM mode
        configureBasic();
        
        _initialized = true;
        Serial.println("[ES7210] Initialized successfully");
        return true;
    }

    bool isInitialized() { return _initialized; }

    void setMicGain(uint8_t gain) {
        if (!_initialized) return;
        uint8_t gainValue = (gain & 0x0F) << 4;
        writeReg(ES7210_MIC1_GAIN_REG43, gainValue);
        writeReg(ES7210_MIC2_GAIN_REG44, gainValue);
        writeReg(ES7210_MIC3_GAIN_REG45, gainValue);
        writeReg(ES7210_MIC4_GAIN_REG46, gainValue);
        Serial.printf("[ES7210] Mic gain set to: %ddB\n", gain * 3);
    }

    void setMicBias(uint8_t bias) {
        if (!_initialized) return;
        writeReg(ES7210_MICBIAS_REG41, bias & 0x03);
    }

    void setVolume(uint8_t volume) {
        if (!_initialized) return;
        writeReg(ES7210_ADC1_DIRECT_DB_REG1B, volume);
        writeReg(ES7210_ADC2_DIRECT_DB_REG1C, volume);
        writeReg(ES7210_ADC3_DIRECT_DB_REG1D, volume);
        writeReg(ES7210_ADC4_DIRECT_DB_REG1E, volume);
    }

    void powerUp() {
        if (!_initialized) return;
        writeReg(ES7210_POWER_DOWN_REG06, 0x00);
        writeReg(ES7210_MIC12_PDN_REG4B, 0x00);
        writeReg(ES7210_MIC34_PDN_REG4C, 0x00);
    }

    void powerDown() {
        if (!_initialized) return;
        writeReg(ES7210_POWER_DOWN_REG06, 0xFF);
        writeReg(ES7210_MIC12_PDN_REG4B, 0xFF);
        writeReg(ES7210_MIC34_PDN_REG4C, 0xFF);
    }

private:
    uint8_t _addr;
    TwoWire* _wire;
    bool _initialized;

    void writeReg(uint8_t reg, uint8_t value) {
        _wire->beginTransmission(_addr);
        _wire->write(reg);
        _wire->write(value);
        uint8_t error = _wire->endTransmission();
        if (error != 0) {
            Serial.printf("[ES7210] Write error reg 0x%02X: %d\n", reg, error);
        }
    }

    uint8_t readReg(uint8_t reg) {
        _wire->beginTransmission(_addr);
        _wire->write(reg);
        _wire->endTransmission(false);
        _wire->requestFrom(_addr, (uint8_t)1);
        return _wire->available() ? _wire->read() : 0xFF;
    }

    void configureBasic() {
        Serial.println("[ES7210] Configuring registers (based on official Espressif driver)...");
        
        // === Exact sequence from es7210_config_codec() ===
        
        // Software reset
        writeReg(ES7210_RESET_REG00, 0xFF);
        writeReg(ES7210_RESET_REG00, 0x32);
        
        // Set initialization time
        writeReg(0x09, 0x30);  // TIME_CONTROL0
        writeReg(0x0A, 0x30);  // TIME_CONTROL1
        
        // Configure HPF for ADC1-4
        writeReg(ES7210_ADC12_HPF2_REG23, 0x2A);
        writeReg(ES7210_ADC12_HPF1_REG22, 0x0A);
        writeReg(ES7210_ADC34_HPF1_REG21, 0x2A);
        writeReg(ES7210_ADC34_HPF2_REG20, 0x0A);
        
        // Clock configuration for 48kHz, MCLK = 256*Fs
        // OSR = 128 (0x20)
        writeReg(ES7210_OSR_REG07, 0x20);
        
        // MAINCLK: adc_div=0x01, doubler=1, dll=1
        writeReg(ES7210_MAINCLK_REG02, 0x01 | (1 << 6) | (1 << 7));  // 0xC1
        
        // LRCK divider for 48kHz
        writeReg(ES7210_LRCK_DIVH_REG04, 0x01);
        writeReg(ES7210_LRCK_DIVL_REG05, 0x00);
        
        // I2S format: 16-bit (0x60) + I2S format (0x00)
        writeReg(ES7210_SDP_INTERFACE1_REG11, 0x60);
        
        // TDM enable (0x02)
        writeReg(ES7210_SDP_INTERFACE2_REG12, 0x02);
        
        // Slave mode
        writeReg(ES7210_MODE_CONFIG_REG08, 0x10);
        
        // Configure analog power and VMID voltage (CRITICAL!)
        writeReg(ES7210_ANALOG_REG40, 0xC3);
        
        // MIC BIAS 2.87V (0x70) for both MIC12 and MIC34
        writeReg(ES7210_MICBIAS_REG41, 0x70);
        writeReg(0x42, 0x70);  // MIC34_BIAS
        
        // Set MIC gain to MAXIMUM 37.5dB (0x0E | 0x10 = 0x1E)
        writeReg(ES7210_MIC1_GAIN_REG43, 0x1E);
        writeReg(ES7210_MIC2_GAIN_REG44, 0x1E);
        writeReg(ES7210_MIC3_GAIN_REG45, 0x1E);
        writeReg(ES7210_MIC4_GAIN_REG46, 0x1E);
        
        // Power on MIC1-4
        writeReg(ES7210_MIC1_LP_REG47, 0x08);
        writeReg(ES7210_MIC2_LP_REG48, 0x08);
        writeReg(ES7210_MIC3_LP_REG49, 0x08);
        writeReg(ES7210_MIC4_LP_REG4A, 0x08);
        
        // Set ADC volume to +32dB (MAXIMUM: 0xFF) for strong signal
        writeReg(ES7210_ADC1_DIRECT_DB_REG1B, 0xFF);
        writeReg(ES7210_ADC2_DIRECT_DB_REG1C, 0xFF);
        writeReg(ES7210_ADC3_DIRECT_DB_REG1D, 0xFF);
        writeReg(ES7210_ADC4_DIRECT_DB_REG1E, 0xFF);
        
        // Power down DLL
        writeReg(ES7210_POWER_DOWN_REG06, 0x04);
        
        // Power on MIC1-4 bias & ADC1-4 & PGA1-4
        writeReg(ES7210_MIC12_PDN_REG4B, 0x0F);
        writeReg(ES7210_MIC34_PDN_REG4C, 0x0F);
        
        // Enable device
        writeReg(ES7210_RESET_REG00, 0x71);
        writeReg(ES7210_RESET_REG00, 0x41);
        
        delay(50);  // Wait for analog to stabilize
        
        Serial.println("[ES7210] Configuration complete");
    }
};

#endif // ES7210_DRIVER_H
