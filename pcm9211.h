/*
 * PCM9211 codec register header
 *
 * Copyright (C) 2021 Nicolò Veronese
 *
 * Author: Nicolò Veronese <nicveronese@gmail.com>
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms and conditions of the GNU General Public License,
 * version 2, as published by the Free Software Foundation.
 */
#ifndef __PCM9211_H_
#define __PCM9211_H_

#include <Arduino.h>
#include <ArduinoLog.h>
#include <Adafruit_I2CDevice.h>

#include "pcm9211_reg.h"

#define PCM9211_I2CADDR 0x5A
#define PCM9211_MAX_SYSCLK 24576000

#define PCM9211_FALLING 0x0
#define PCM9211_RISING 0x1

enum PCM9211_POWER
{
    PCM9211_POWER_ADC,
    PCM9211_POWER_DIR,
    PCM9211_POWER_DIT,
    PCM9211_POWER_CLK,
};

enum PCM9211_AUDIO_FORMATS
{
    PCM9211_FMT_I2S,     /* I2S mode */
    PCM9211_FMT_RIGHT_J, /* Right Justified mode */
    PCM9211_FMT_LEFT_J,  /* Left Justified mode */
};

/* INT0/ERROR select */
enum PCM9211_INT0_GROUP
{
    PCM9211_ERROR_INT0_ERROR,
    PCM9211_ERROR_INT0_INT0,
    PCM9211_ERROR_INT0_HIZ = 0xFF,
};

/* INT1/NPCM select */
enum PCM9211_INT1_GROUP
{
    PCM9211_NPCM_INT1_NPCM,
    PCM9211_NPCM_INT1_INT1,
    PCM9211_NPCM_INT1_HIZ = 0xFF,
};

/* MPIO group functions */
enum PCM9211_MPIO_PORT
{
    PCM9211_MPIO_A,
    PCM9211_MPIO_B,
    PCM9211_MPIO_C,
};

enum PCM9211_ADC_RATES
{
    PCM9211_ADC_RATE_48000 = 48000,
    PCM9211_ADC_RATE_96000 = 96000,
};

enum PCM9211_ADC_MODE
{
    PCM9211_ADC_SLAVE,
    PCM9211_ADC_SLAVE_EXTERNAL,
    PCM9211_ADC_MASTER_512,
    PCM9211_ADC_MASTER_256,
};

enum PCM9211_ADC_THRESHOLD
{
    PCM9211_ADC_THR_12,
    PCM9211_ADC_THR_24,
    PCM9211_ADC_THR_36,
    PCM9211_ADC_THR_OFF = 0xFF,
};

/* MPIO flags/gpio select */

enum PCM9211_MPIO_GPIO_MODE
{
    PCM9211_MPIO_DIR_FLAGS,
    PCM9211_MPIO_GPIO_INPUT,
    PCM9211_MPIO_GPIO_OUTPUT,
};

enum PCM9211_MPIO_GPIO_PIN
{
    PCM9211_MPIO_MPx0,
    PCM9211_MPIO_MPx1,
    PCM9211_MPIO_MPx2,
    PCM9211_MPIO_MPx3,
};

static const unsigned int pcm9211_sck_ratios[] = {1, 2, 4, 8};
static const unsigned int pcm9211_bck_ratios[] = {2, 4, 8, 16};
static const unsigned int pcm9211_lrck_ratios[] = {128, 256, 512, 1024};
#define PCM9211_NUM_SCK_RATIOS 4
#define PCM9211_NUM_BCK_RATIOS 4
#define PCM9211_NUM_LRCK_RATIOS 4

static const unsigned int pcm9211_sbck_ratios[] = {2, 4, 8, 16, 32};
static const unsigned int pcm9211_slrck_ratios[] = {128, 256, 512, 1024, 2048};
#define PCM9211_NUM_SBCK_RATIOS 5
#define PCM9211_NUM_SLRCK_RATIOS 5

static const int pcm_biphase_rates[] = {
    0, 8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100,
    48000, 64000, 88200, 96000, 128000, 176400, 192000};

class PCM9211
{
public:
    typedef bool (*PCM9211CallbackFunction)(uint8_t npcm, uint8_t dtscd, uint32_t dirRate);
    typedef bool (*PCM9211FunctionWithSender)(const void *sender, uint8_t npcm, uint8_t dtscd, uint32_t dirRate);

    // Library Functions
    PCM9211(uint8_t addr = PCM9211_I2CADDR, TwoWire *theWire = &Wire,
            int16_t rst_pin = -1, int16_t irq_pin = -1, int8_t irq_polarity = PCM9211_FALLING,
            uint32_t sysclk = PCM9211_MAX_SYSCLK);
    ~PCM9211(void);

    bool begin(uint32_t rate, uint8_t format,
               uint8_t mpio_a = PCM9211_MPIOA_GROUP_CLKST_VOUT_XMCK_INT0,
               uint8_t mpio_b = PCM9211_MPIOB_GROUP_AUXIN2,
               uint8_t mpio_c = PCM9211_MPIOC_GROUP_AUXIN1);

    bool isInitialized();
    bool isIRQAttached();
    bool reset(bool hard = false);

    int setIRQ0(uint8_t mode, uint8_t polarity, uint8_t config);
    int setIRQ1(uint8_t mode, uint8_t polarity, uint8_t config);

    int getIRQ0(uint8_t *value);
    int getIRQ1(uint8_t *value);

    int mpoPinmux(uint8_t mpo0, uint8_t mpo1);
    int mpioPinmux(uint8_t mpio_a, uint8_t mpio_b, uint8_t mpio_c);

    int masterClockOut(bool enable, uint8_t divider);
    int secondaryXTIClock(unsigned int rate, unsigned int width);

    void setUpdateHandler(PCM9211CallbackFunction onUpdateFunction);
    void setUpdateHandler(PCM9211FunctionWithSender onUpdateFunctionWithSender, void *senderPtr = nullptr);

    bool processIRQ();
    bool processNPCM();

    /*
     * Power Management
     */
    int powerEnable(uint8_t peripheral);
    int powerDisable(uint8_t peripheral);

    /*
     * Input Configuration
     */

    // DIR Configuration
    void dirMode(uint8_t mode);

    int setDirFormat(uint8_t format);
    int getDirFormat();

    int setDirCoaxAmp(bool rx0, bool rx1);
    int getDirCoaxAmp();

    int getDirRate(bool update);
    bool getBurstPreamble(uint8_t *buffer, bool update = false);

    // ADC Configuration
    int adcMode(uint8_t mode = PCM9211_ADC_SLAVE, uint8_t threshold = PCM9211_ADC_THR_OFF);

    int setADCFormat(uint32_t rate, uint8_t format);
    int getADCFormat();

    int setADCGain(uint8_t leftGain, uint8_t rightGain);
    int getADCGain(uint8_t *leftGain, uint8_t *rightGain);

    //
    int setADCGain(uint8_t gain)
    {
        return this->setADCGain(gain, gain);
    }

    int setADCGainDB(int16_t db)
    {
        return setADCGain(_mapDb(db, -10050, 50, 14, 255));
    }

    int setADCMute(bool left, bool right);
    int getADCMute();

    //
    int setADCMute(bool mute)
    {
        return setADCMute(mute, mute);
    }

    /*
     * Data Routing
     */

    // DIR Routing
    int setDirMux(uint8_t source);
    int getDirMux();

    // PCM Output Routing
    int setOutputMux(uint8_t mux, uint8_t dataSource, uint8_t clkSource = 0xFF);
    int getOutputMux(uint8_t mux, bool biphase = false);

    /*
     * MPIO as GPIO
     */

    // MPIO GPIO Alts
    int mpioMode(uint8_t port, uint8_t pin, uint8_t mode);
    int mpioFlag(uint8_t port, uint8_t pin, uint8_t flag);

    uint8_t readMpio(uint8_t port, uint8_t pin);
    uint8_t readMpio(uint8_t port);

    int writeMpio(uint8_t port, uint8_t pin, uint8_t value);
    int writeMpio(uint8_t port, uint8_t value);

private:
    int _init(uint32_t rate, uint8_t format, uint8_t mpio_a, uint8_t mpio_b, uint8_t mpio_c);
    int _adcClockConfig(uint8_t adcMode, uint32_t adcRate);
    int _setFormat(uint8_t adcFormat, uint8_t dtiFormat);

    // TODO RATE IS 32bit
    int _readDirRate();
    int _readDirLocked();
    int _readBurstPreamble();

    uint8_t _mapDb(int16_t x, int16_t min, uint16_t step, uint8_t minOff, uint8_t maxOff)
    {
        uint8_t val = minOff + (x - min) / step;
        return val > maxOff ? maxOff : val;
    }

    int updateRegister(uint8_t reg, uint8_t mask, uint8_t value, uint8_t *buffer = nullptr);
    int read8(uint8_t addr, uint8_t *buffer);
    int write8(uint8_t addr, uint8_t data);
    int readArray(uint8_t addr, uint8_t *buffer, size_t length);

protected:
    // I2C Bus interface
    Adafruit_I2CDevice *i2c_dev = nullptr;

    // GPIOs
    int16_t _rstPin;  ///< The Arduino pin connected to reset (-1 if unused)
    int16_t _irq0Pin; ///< The Arduino pin connected to irq (-1 if unused)
    uint8_t _irq0Polarity;

    // Status
    uint32_t sysclk;
    bool _initialized;
    bool _irqAttached;

    // DIR
    uint8_t _dirFormat;
    uint32_t _dirRate;

    // ADC
    uint8_t _adcMode;
    uint8_t _adcFormat;
    uint32_t _adcRate;

    uint8_t _burstPreamble[4];
    uint8_t _npcmState;

    // MPIOs configuration
    uint8_t _mpio_group_a;
    uint8_t _mpio_group_b;
    uint8_t _mpio_group_c;

private:
    // C-style callbacks can't use non-static methods,
    // so we use a static method that receives "this"
    // as the sender argument: https://wiki.c2.com/?VirtualStaticIdiom
    static void pcm9211InterruptHandler(const void *sender)
    {
        ((PCM9211 *)sender)->processIRQ();
    }

    // Callback stuff
    PCM9211CallbackFunction _onUpdateFunction = nullptr;
    PCM9211FunctionWithSender _onUpdateFunctionWithSender = nullptr;
    void *_senderPtr = nullptr;
};

#endif