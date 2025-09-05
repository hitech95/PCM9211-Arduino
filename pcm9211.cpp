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
#include "errno.h"
#include "pcm9211.h"

/*
 * PCM9211 Library stuff
 */
PCM9211::PCM9211(uint8_t addr, TwoWire *theWire,
                 int16_t rst_pin, int16_t irq_pin, int8_t irq_polarity,
                 uint32_t sysclk)
{
    i2c_dev = new Adafruit_I2CDevice(addr, theWire);

    this->sysclk = sysclk;
    this->_rstPin = rst_pin;
    this->_irq0Pin = irq_pin;
    this->_irq0Polarity = irq_polarity;

    this->_initialized = false;
    this->_irqAttached = false;

    Log.error(F("irq_pin constructor (%d)!\n"), irq_pin);
}

PCM9211::~PCM9211(void)
{
    if (i2c_dev)
        delete i2c_dev;
}

/**
 * @brief Begin the I2C connection
 * @param addr I2C address for the device.
 * @param wire Pointer to Wire instance
 * @param rst_pin Pin to be used for reset operation
 * @param irq_pin Pin to be used for irq operation
 * @return True if the device was successfully initialized, otherwise false.
 */
bool PCM9211::begin(uint32_t rate, uint8_t format, uint8_t mpio_a, uint8_t mpio_b, uint8_t mpio_c)
{
    if (!i2c_dev->begin())
    {
        Log.error(F("Did not find device at %X\n"), i2c_dev->address());
        return false;
    }
    Log.info(F("Device found on address %X\n"), i2c_dev->address());

    this->_initialized = _init(rate, format, mpio_a, mpio_b, mpio_c) == 0;

    Log.info(F("Device initialized on address %X: %d\n"), i2c_dev->address(), this->_initialized);
    return this->_initialized;
}

/**
 * @brief Return the initialization status
 * @return True if the device was successfully initialized, otherwise false.
 */
bool PCM9211::isInitialized()
{
    return this->_initialized;
}

/**
 * @brief Return if a IRQ Pin has been registered to the handler
 * @return True if the device was successfully initialized, otherwise false.
 */
bool PCM9211::isIRQAttached()
{
    return this->_irqAttached;
}

/**
 * @brief Reset the device
 * @param hard Use hardware reset or software reset.
 * @return True if the device was successfully initialized, otherwise false.
 */
bool PCM9211::reset(bool hard)
{
    int ret;

    /* Use reset gpio if available, otherwise soft-reset */
    if (_rstPin != -1 && hard)
    {
        digitalWrite(_rstPin, 0);
        delay(50);
        digitalWrite(_rstPin, 1);
    }
    else
    {
        ret = updateRegister(PCM9211_SYS_RESET,
                             PCM9211_SYS_RESET_MRST, 0);
        if (ret)
        {
            Log.error(F("Could not reset device: %d\n"), ret);
            return false;
        }
        delay(150);
    }

    this->_initialized = false;

    return true;
}

/**
 * @brief Set the operation of IRQ0 Pin
 * @param mode Set the pinmux mode.
 * @param polarity Polarity of the pn for error on irq reporting
 * @param config Mask to define which event trigger this pin.
 * @return Result status.
 */
int PCM9211::setIRQ0(uint8_t mode, uint8_t polarity, uint8_t config)
{
    uint8_t errsel = 0;
    uint8_t errhz = 0;
    int ret = 0;
    this->_irq0Polarity = polarity;

    switch (mode)
    {
    case PCM9211_ERROR_INT0_ERROR:
        errsel = !PCM9211_ERROR_INT0_ERRSEL_MASK;
        errhz = !PCM9211_ERROR_INT0_ERRHZ_MASK;
        break;

    case PCM9211_ERROR_INT0_INT0:
        errsel = PCM9211_ERROR_INT0_ERRSEL_MASK;
        errhz = !PCM9211_ERROR_INT0_ERRHZ_MASK;
        break;
    case PCM9211_ERROR_INT0_HIZ:
    default:
        errsel = !PCM9211_ERROR_INT0_ERRSEL_MASK;
        errhz = PCM9211_ERROR_INT0_ERRHZ_MASK;
        break;
    }

    /* Set interrupt to use positive polarity */
    ret = updateRegister(PCM9211_INT_POLARITY,
                         PCM9211_INT0_POLARITY_POS_MASK,
                         _irq0Polarity ? PCM9211_INT0_POLARITY_POS_MASK : 0);
    if (ret)
    {
        Log.error(F("Failed to configure int0 polarity: %d\n"), ret);
        return ret;
    }

    /* Set INT0/ERROR pin group */
    ret = updateRegister(PCM9211_ERR_OUT,
                         PCM9211_ERROR_INT0_ERRHZ_MASK | PCM9211_ERROR_INT0_ERRSEL_MASK,
                         errhz | errsel);
    if (ret)
    {
        Log.error(F("Failed to configure ERROR/INT0 group: %d\n"), ret);
        return ret;
    }

    ret = write8(PCM9211_INT0_CAUSE, config);
    if (ret)
    {
        Log.error(F("Failed to configure INT0_CAUSE: %d\n"), ret);
        return ret;
    }

    return ret;
}

/**
 * @brief Set the operation of IRQ1 Pin
 * @param mode Set the pinmux mode.
 * @param polarity Polarity of the pn for error on irq reporting
 * @param config Mask to define which event trigger this pin.
 * @return Result status.
 */
int PCM9211::setIRQ1(uint8_t mode, uint8_t polarity, uint8_t config)
{
    uint8_t npcmsel = 0;
    uint8_t npcmhz = 0;
    int ret;

    switch (mode)
    {
    case PCM9211_NPCM_INT1_NPCM:
        npcmsel = !PCM9211_NPCM_INT1_NPCMSEL_MASK;
        npcmhz = !PCM9211_NPCM_INT1_NPCMHZ_MASK;
        break;

    case PCM9211_NPCM_INT1_INT1:
        npcmsel = PCM9211_NPCM_INT1_NPCMSEL_MASK;
        npcmhz = !PCM9211_NPCM_INT1_NPCMHZ_MASK;
        break;
    case PCM9211_NPCM_INT1_HIZ:
    default:
        npcmsel = !PCM9211_NPCM_INT1_NPCMSEL_MASK;
        npcmhz = PCM9211_NPCM_INT1_NPCMHZ_MASK;
        break;
    }

    /* Set interrupt to use positive polarity */
    ret = updateRegister(PCM9211_INT_POLARITY,
                         PCM9211_INT1_POLARITY_POS_MASK,
                         polarity ? PCM9211_INT1_POLARITY_POS_MASK : 0);
    if (ret)
    {
        Log.error(F("Failed to configure int0 polarity: %d\n"), ret);
        return ret;
    }

    /* Set INT0/ERROR pin group */
    ret = updateRegister(PCM9211_ERR_OUT,
                         PCM9211_NPCM_INT1_NPCMHZ_MASK | PCM9211_NPCM_INT1_NPCMSEL_MASK,
                         npcmhz | npcmsel);
    if (ret)
    {
        Log.error(F("Failed to configure NPCM/INT1 group: %d\n"), ret);
        return ret;
    }

    ret = write8(PCM9211_INT1_CAUSE, config);
    if (ret)
    {
        Log.error(F("Failed to configure INT1_CAUSE: %d\n"), ret);
        return ret;
    }

    return ret;
}

/**
 * @brief Get the status of IRQ0 Pin.
 * @param value The pointer for the return value.
 * @return Result status.
 */
int PCM9211::getIRQ0(uint8_t *value)
{
    int ret = read8(PCM9211_INT0_OUT, value);
    if (ret)
    {
        Log.error(F("Failed to read INT0_OUT: %d\n"), ret);
        return ret;
    }

    return ret;
}

/**
 * @brief Get the status of IRQ1 Pin.
 * @param value The pointer for the return value.
 * @return Result status.
 */
int PCM9211::getIRQ1(uint8_t *value)
{
    int ret = read8(PCM9211_INT1_OUT, value);
    if (ret)
    {
        Log.error(F("Failed to read INT1_OUT: %d\n"), ret);
        return ret;
    }

    return ret;
}

/**
 * @brief Configure MPO Groups.
 * @param mpo0 The group of MPO0 pin.
 * @param mpo1 The group of MPO1 pin.
 * @return Result status.
 */
int PCM9211::mpoPinmux(uint8_t mpo0, uint8_t mpo1)
{
    int ret = write8(PCM9211_MPO_1_0_FUNC,
                     (mpo1 << PCM9211_MPOxOUT_SHIFT(1)) | (mpo0 << PCM9211_MPOxOUT_SHIFT(0)));
    if (ret)
    {
        Log.error(F("Failed to write mpo group functions: %d\n"), ret);
        return ret;
    }

    return ret;
}

/**
 * @brief Configure MPIO Groups.
 * @param mpio_a The group of MPIO-A pin.
 * @param mpio_b The group of MPIO-B pin.
 * @param mpio_c The group of MPIO-C pin.
 * @return Result status.
 */
int PCM9211::mpioPinmux(uint8_t mpio_a, uint8_t mpio_b, uint8_t mpio_c)
{
    uint8_t values[4];
    uint8_t val;
    size_t i;

    int ret = write8(PCM9211_MPIO_GROUP,
                     (mpio_a << PCM9211_MPASEL_SHIFT) |
                         (mpio_b << PCM9211_MPBSEL_SHIFT) |
                         (mpio_c << PCM9211_MPCSEL_SHIFT));
    if (ret)
    {
        Log.error(F("Failed to write mpio group functions: %d\n"), ret);
        return ret;
    }

    return ret;
}

/**
 * @brief Configure Msster Clock Pin (MCO).
 * @param enable Enable or disable the pin.
 * @param divider The clock divider, source is sysclk.
 * @return Result status.
 */
int PCM9211::masterClockOut(bool enable, uint8_t divider)
{
    uint8_t value;
    int ret;

    if (divider > 0)
    {
        switch (divider)
        {
        case 8:
            value = 0b11;
            break;
        case 4:
            value = 0b10;
            break;
        case 2:
            value = 0b01;
            break;
        case 1:
            value = 0b00;
            break;

        default:
            return -EINVAL;
        }

        ret = updateRegister(PCM9211_OSC_CTRL,
                             0x3 << 2, value << 2);
        if (ret)
        {
            Log.error(F("Failed to configure XMCKDIV divider: %d\n"), ret);
            return ret;
        }
    }

    ret = updateRegister(PCM9211_OSC_CTRL,
                         (1 << 4), enable << 4);
    if (ret)
    {
        Log.error(F("Failed to configure XMCKEN gate: %d\n"), ret);
        return ret;
    }

    ret = updateRegister(PCM9211_MPIO_C_MPIO_A_HIZ,
                         (1 << 2), (!enable) << 2);
    if (ret)
    {
        Log.error(F("Failed to configure MPA2HZ: %d\n"), ret);
        return ret;
    }

    return ret;
}

/**
 * @brief Configure Secondary Clock Pin (XTI).
 * @param enable Enable or disable the pin.
 * @param divider The clock divider, source is sysclk.
 * @return Result status.
 */
int PCM9211::secondaryXTIClock(unsigned int rate, unsigned int width)
{
    unsigned int bck;

    uint8_t ratio;
    size_t i;

    int ret;
    bck = rate * width * 2;

    /* Bitclock setup */
    ratio = this->sysclk / bck;
    for (i = 0; i < PCM9211_NUM_SBCK_RATIOS; i++)
    {
        if (pcm9211_sbck_ratios[i] == ratio)
            break;
    }
    if (i == PCM9211_NUM_SBCK_RATIOS)
    {
        Log.error(F("SBCK divider %d is not supported\n"),
                  ratio);
        return -EINVAL;
    }
    ret = updateRegister(PCM9211_XTI_SEC_FREQ,
                         PCM9211_XTI_SEC_SBCK_MASK, i << PCM9211_XTI_SEC_SBCK_SHIFT);
    if (ret)
    {
        Log.error(F("Failed to configure SBCK divider: %d\n"), ret);
        return ret;
    }

    /* Frameclock setup */
    ratio = this->sysclk / rate;
    for (i = 0; i < PCM9211_NUM_SLRCK_RATIOS; i++)
    {
        if (pcm9211_slrck_ratios[i] == ratio)
            break;
    }
    if (i == PCM9211_NUM_SLRCK_RATIOS)
    {
        Log.error(F("SLRCK divider %d is not supported\n"), ratio);
        return -EINVAL;
    }
    ret = updateRegister(PCM9211_XTI_SEC_FREQ,
                         PCM9211_XTI_SEC_SLRCK_MASK,
                         i << PCM9211_XTI_SEC_SLRCK_SHIFT);
    if (ret)
    {
        Log.error(F("Failed to configure SLRCK divider: %d\n"), ret);
        return ret;
    }

    return ret;
}

void PCM9211::setUpdateHandler(PCM9211CallbackFunction onUpdateFunction)
{
    _onUpdateFunction = onUpdateFunction;
    _onUpdateFunctionWithSender = nullptr;
    _senderPtr = nullptr;
}

void PCM9211::setUpdateHandler(PCM9211FunctionWithSender onUpdateFunctionWithSender, void *senderPtr)
{
    _onUpdateFunction = nullptr;
    _onUpdateFunctionWithSender = onUpdateFunctionWithSender;
    _senderPtr = senderPtr;
    // for backwards compatibility, the default _senderPtr is "this", but you can't use "this" as a default argument
    if (!senderPtr)
        _senderPtr = this;
}

bool PCM9211::processIRQ()
{
    uint8_t cause;
    int8_t rate;
    int8_t ret;

    if (!this->_initialized)
    {
        return false;
    }

    ret = read8(PCM9211_INT0_OUT, &cause);
    if (ret)
    {
        Log.error(F("Failed to read int0 cause: %d\n"), ret);
        return false;
    }

    if (!cause)
    {
        return false;
    }

    Log.verbose(F("ERROR 0 detected: %x\n"), cause);
fs:
    if (cause & PCM9211_INT0_MFSCHG0_MASK)
    {
        /* Interrupt is generated before the Fs calculation has
         * finished. Give it time to settle.
         */
        delay(6);
        rate = this->_readDirRate();

        if (rate < 0)
        {
            Log.error(F("Failed to retrieve DIR rate: %d\n"), rate);
            goto preamble;
        }

        if (rate == this->_dirRate)
            goto preamble;

        this->_dirRate = rate;
        Log.verbose(F("DIR sampling rate changed to: %d\n"), rate);
    }

preamble:
    if ((cause & PCM9211_INT0_MPCRNW0_MASK))
    {
        if (this->_readBurstPreamble() < 0)
            goto npcm;
    }

npcm:
    if ((cause & PCM9211_INT0_MNPCM0_MASK))
    {
        /* PCM9211 does not generate an interrupt for NPCM0 1->0
         * transition, but continuously generates interrupts as long as
         * NPCM0 is high.
         *
         * Use the callback function to call processNPCM() a timeout,
         * if interrupt is received before the timeout expired and
         * the flag is still set then reset the timeout counter.
         */

        if ((cause & PCM9211_INT0_MNPCM0_MASK) !=
            (this->_npcmState & PCM9211_INT0_MNPCM0_MASK))
            Log.verbose(F("NPCM status on interrupt: %d\n"),
                        (cause & PCM9211_INT0_MNPCM0_MASK) ==
                            PCM9211_INT0_MNPCM0_MASK);

        this->_npcmState = (this->_npcmState &
                            ~PCM9211_INT0_MNPCM0_MASK) |
                           (cause & PCM9211_INT0_MNPCM0_MASK);
    }

dts:
    if (cause & PCM9211_INT0_MDTSCD0_MASK)
    {
        Log.verbose(F("DTSCD status on interrupt: %d\n"),
                    (cause & PCM9211_INT0_MDTSCD0_MASK) ==
                        PCM9211_INT0_MDTSCD0_MASK);
        this->_npcmState |= PCM9211_INT0_MDTSCD0_MASK;
    }

    if (_onUpdateFunction || _onUpdateFunctionWithSender)
    {
        Log.verbose(F("Notify PCM status changed.\n"));

        if (_onUpdateFunction)
        {
            return _onUpdateFunction(
                this->_npcmState & PCM9211_INT0_MNPCM0_MASK,
                this->_npcmState & PCM9211_INT0_MDTSCD0_MASK,
                this->_dirRate);
        }
        else if (_onUpdateFunctionWithSender)
        {
            return _onUpdateFunctionWithSender(_senderPtr,
                                               this->_npcmState & PCM9211_INT0_MNPCM0_MASK,
                                               this->_npcmState & PCM9211_INT0_MDTSCD0_MASK,
                                               this->_dirRate);
        }
    }

    return false;
}

bool PCM9211::processNPCM()
{
    uint8_t oldState = this->_npcmState;

    /* Clear NPCM & DTSCD, as DTSCD is only valid as long as NPCM is */
    this->_npcmState &= ~(PCM9211_INT0_MNPCM0_MASK |
                          PCM9211_INT0_MDTSCD0_MASK);

    Log.verbose(F("Clear NPCM flag after timeout\n"));

    if (_onUpdateFunction || _onUpdateFunctionWithSender)
    {
        if (_onUpdateFunction)
        {
            return _onUpdateFunction(
                oldState & PCM9211_INT0_MNPCM0_MASK,
                oldState & PCM9211_INT0_MDTSCD0_MASK,
                this->_dirRate);
        }
        else if (_onUpdateFunctionWithSender)
        {
            return _onUpdateFunctionWithSender(_senderPtr,
                                               oldState & PCM9211_INT0_MNPCM0_MASK,
                                               oldState & PCM9211_INT0_MDTSCD0_MASK,
                                               this->_dirRate);
        }
    }

    return false;
}

/*
 * Power Management
 */
int PCM9211::powerEnable(uint8_t peripheral)
{
    int ret;
    uint8_t mask = 0;

    switch (peripheral)
    {
    case PCM9211_POWER_ADC:
        mask = PCM9211_SYS_PDOWN_ADDIS;
        break;
    case PCM9211_POWER_DIR:
        mask = PCM9211_SYS_PDOWN_RXDIS;
        break;
    case PCM9211_POWER_DIT:
        mask = PCM9211_SYS_PDOWN_TXDIS;
        break;
    case PCM9211_POWER_CLK:
        mask = PCM9211_SYS_PDOWN_XODIS;
        break;
    default:
        return -EINVAL;
    }

    ret = updateRegister(PCM9211_SYS_RESET, mask, 0x00);
    if (ret)
    {
        Log.error(F("Failed to update PCM9211_SYS_RESET: %d\n"), ret);
        return ret;
    }

    return ret;
}

int PCM9211::powerDisable(uint8_t peripheral)
{
    int ret;
    uint8_t value = 0;

    switch (peripheral)
    {
    case PCM9211_POWER_ADC:
        value = PCM9211_SYS_PDOWN_ADDIS;
        break;
    case PCM9211_POWER_DIR:
        value = PCM9211_SYS_PDOWN_RXDIS;
        break;
    case PCM9211_POWER_DIT:
        value = PCM9211_SYS_PDOWN_TXDIS;
        break;
    case PCM9211_POWER_CLK:
        value = PCM9211_SYS_PDOWN_XODIS;
        break;
    default:
        return -EINVAL;
    }

    ret = updateRegister(PCM9211_SYS_RESET, value, value);
    if (ret)
    {
        Log.error(F("Failed to update PCM9211_SYS_RESET: %d\n"), ret);
        return ret;
    }

    return ret;
}

/*
 * Input Configuration
 */

// DIR Configuration
int PCM9211::setDirFormat(uint8_t format)
{
    this->_dirFormat = format;
    return this->_setFormat(this->_adcFormat, this->_dirFormat);
}

int PCM9211::getDirFormat()
{
    return this->_dirFormat;
}

int PCM9211::setDirCoaxAmp(bool rx0, bool rx1)
{
    int ret = updateRegister(PCM9211_DIR_INP_BIPHASE,
                             PCM9211_DIR_INP_RXxDIS_MAKS,
                             (rx0 << PCM9211_DIR_INP_RX0DIS_SHIFT) |
                                 (rx1 << PCM9211_DIR_INP_RX1DIS_SHIFT));
    if (ret)
    {
        Log.error(F("Failed to write COAX AMP: %d\n"), ret);
        return ret;
    }

    return ret;
}

int PCM9211::getDirCoaxAmp()
{
    int ret;
    uint8_t val;

    ret = read8(PCM9211_DIR_INP_BIPHASE, &val);
    if (ret)
    {
        Log.error(F("Failed to read COAX AMP: %d\n"), ret);
        return ret;
    }

    return (val & PCM9211_DIR_INP_RXxDIS_MAKS) >> PCM9211_ADMUTx_SHIFT;
}

int PCM9211::getDirRate(bool update)
{
    if (update)
    {
        this->_dirRate = this->_readDirRate();
    }

    return this->_dirRate;
}

bool PCM9211::getBurstPreamble(uint8_t *buffer, bool update)
{
    if (update && this->_readBurstPreamble())
    {
        Log.error(F("Failed to read Burst Preamble\n"));
        return false;
    }

    return memcpy(buffer, this->_burstPreamble, 4);
}

// ADC Configuration
int PCM9211::adcMode(uint8_t mode, uint8_t threshold)
{
    uint8_t adifmd = 0;
    uint8_t adlvlth = 0;
    uint8_t oadlvl = 0;

    int ret = 0;

    switch (mode)
    {
    case PCM9211_ADC_SLAVE:
        adifmd = PCM9211_ADIFMD_SLAVE;
        break;

    case PCM9211_ADC_SLAVE_EXTERNAL:
        adifmd = PCM9211_ADIFMD_SLAVE;
        // TODO - Switch MPIO B
        break;

    case PCM9211_ADC_MASTER_512:
        adifmd = PCM9211_ADIFMD_MASTER_512;
        // TODO - Switch MPIO C 0x01
        /* code */
        break;
    case PCM9211_ADC_MASTER_256:
        adifmd = PCM9211_ADIFMD_MASTER_256;
        // TODO - Switch MPIO C 0x01
        /* code */
        break;

    default:
        Log.error(F("ADC mode %d unsupported.\n"), mode);
        return -EINVAL;
    }


    // Setup ADC Mode: slave, 512fs, 256fs 
    this->_adcMode = mode;
    ret = updateRegister(PCM9211_ADC_CTRL2,
                         PCM9211_ADIFMD_MASK, adifmd << PCM9211_ADIFMD_SHIFT);
    if (ret)
    {
        Log.error(F("Failed to configure ADIFMD: %d\n"), ret);
        return ret;
    }

    switch (threshold)
    {
    default:
    case PCM9211_ADC_THR_OFF:
        adlvlth = PCM9211_ADC_THR_12;
        // Mask IRQ
        oadlvl = PCM9211_INT1_MADLVL1_MASK;
        break;
    case PCM9211_ADC_THR_12:
    case PCM9211_ADC_THR_24:
    case PCM9211_ADC_THR_36:
        adlvlth = threshold;
        // Unmask IRQ
        oadlvl = !PCM9211_INT1_MADLVL1_MASK;
        break;
    }

    ret = updateRegister(PCM9211_INT_POLARITY,
                         PCM9211_ADLVLTH_MASK, adlvlth << PCM9211_ADLVLTH_SHIFT);
    if (ret)
    {
        Log.error(F("Failed to configure ADLVLTH: %d\n"), ret);
        return ret;
    }

    ret = updateRegister(PCM9211_INT1_CAUSE, PCM9211_INT1_MADLVL1_MASK, oadlvl);
    if (ret)
    {
        Log.error(F("Failed to configure IRQ1 OADLVL MASK: %d\n"), ret);
        return ret;
    }

    return ret;
}

int PCM9211::setADCFormat(uint32_t rate, uint8_t format)
{
    int ret;

    this->_adcRate = rate;
    this->_adcFormat = format;

    ret = this->_adcClockConfig(this->_adcMode, this->_adcRate);
    if (ret)
    {
        Log.error(F("Failed to write ADC CLK dividers: %d\n"), ret);
        return ret;
    }

    ret = this->_setFormat(this->_adcFormat, this->_dirFormat);
    if (ret)
    {
        Log.error(F("Failed to write ADC or DIR format: %d\n"), ret);
        return ret;
    }
    return ret;
}

int PCM9211::getADCFormat()
{
    return this->_adcFormat;
}

int PCM9211::setADCGain(uint8_t leftGain, uint8_t rightGain)
{
    int ret;

    ret = write8(PCM9211_ADC_L_CH_ATT, leftGain);
    if (ret)
    {
        Log.error(F("Failed to write ADC Left Gain: %d\n"), ret);
        return ret;
    }

    ret = write8(PCM9211_ADC_R_CH_ATT, rightGain);
    if (ret)
    {
        Log.error(F("Failed to write ADC Right Gain: %d\n"), ret);
        return ret;
    }

    return ret;
}

int PCM9211::getADCGain(uint8_t *leftGain, uint8_t *rightGain)
{
    int ret;

    ret = read8(PCM9211_ADC_L_CH_ATT, leftGain);
    if (ret)
    {
        Log.error(F("Failed to read ADC Left Gain: %d\n"), ret);
        return ret;
    }

    ret = read8(PCM9211_ADC_R_CH_ATT, rightGain);
    if (ret)
    {
        Log.error(F("Failed to read ADC Right Gain: %d\n"), ret);
        return ret;
    }

    return ret;
}

int PCM9211::setADCMute(bool left, bool right)
{
    int ret;

    ret = updateRegister(PCM9211_ADC_CTRL3,
                         PCM9211_ADMUTx_MASK, (right << 1) | left);
    if (ret)
    {
        Log.error(F("Failed to write ADC mute: %d\n"), ret);
        return ret;
    }

    return ret;
}

int PCM9211::getADCMute()
{
    int ret;
    uint8_t val;

    ret = read8(PCM9211_ADC_CTRL3, &val);
    if (ret)
    {
        Log.error(F("Failed to read ADC mute: %d\n"), ret);
        return ret;
    }

    return (val & PCM9211_ADMUTx_MASK) >> PCM9211_ADMUTx_SHIFT;
}

/*
 * Data Routing
 */
int PCM9211::setDirMux(uint8_t source)
{
    int ret;

    if (source != PCM9211_TXOUT &&
        (source < 0 || source > PCM9211_RXIN11))
    {
        return -EINVAL;
    }

    ret = updateRegister(PCM9211_DIR_INP_BIPHASE,
                         PCM9211_DIR_INP_RXSEL_MAKS, source);
    if (ret)
    {
        Log.error(F("Failed to read selected source: %d\n"), ret);
        return ret;
    }

    return source;
}

// DIR Audio Routing
int PCM9211::getDirMux()
{
    int ret;
    uint8_t val;

    ret = read8(PCM9211_DIR_INP_BIPHASE, &val);
    if (ret)
    {
        Log.error(F("Failed to read selected source: %d\n"), ret);
        return ret;
    }

    return val;
}

// PCM output routing
int PCM9211::setOutputMux(uint8_t mux, uint8_t dataSource, uint8_t clkSource)
{
    uint8_t port;
    uint8_t maxPort;
    uint8_t val;
    uint8_t reg = 0;
    int ret;

    switch (mux)
    {
    case PCM9211_MAIN_OUT_MUX:
        reg = PCM9211_MAIN_OUT_SOURCE;
        maxPort = PCM9211_MUX_SRC_AUXIN2;
        break;
    case PCM9211_DIT_OUT_MUX:
        reg = PCM9211_DIT_CTRL1;
        maxPort = PCM9211_MUX_SRC_AUXIN2;
        break;
    case PCM9211_AUX_OUT_MUX:
        reg = PCM9211_AUX_OUT_SOURCE;
        maxPort = PCM9211_MUX_SRC_AUXIN1;
        break;
    default:
        Log.error(F("Invalid MUX %X"), mux);
        return -EINVAL;
    }

    if (dataSource < 0 || dataSource > maxPort)
    {
        Log.error(F("Invalid MUX data source %X\n"), dataSource);
        return -EINVAL;
    }

    if (clkSource == 0xFF)
    {
        clkSource = dataSource;
    }
    else if (clkSource < 0 || clkSource > maxPort)
    {
        Log.error(F("Invalid MUX clk source %X\n"), clkSource);
        return -EINVAL;
    }

    ret = updateRegister(reg,
                         PCM9211_XXPSRC_MASK | PCM9211_XXSSRC_MASK,
                         (dataSource << PCM9211_MUX_XXPSRC_SHIFT) |
                             (clkSource << PCM9211_MUX_XXSSRC_SHIFT));

    if (ret)
    {
        Log.error(F("Failed to write selected source: %d\n"), ret);
        return ret;
    }

    if (dataSource == PCM9211_MUX_SRC_AUTO)
    {
        port = this->_readDirLocked() ? PCM9211_MUX_SRC_DIR : PCM9211_MUX_SRC_ADC;
    }

    return port;
}

int PCM9211::getOutputMux(uint8_t mux, bool biphase)
{
    uint8_t val;
    uint8_t port;
    uint8_t reg = 0;
    int ret;

    switch (mux)
    {
    case PCM9211_MAIN_OUT_MUX:
        reg = PCM9211_MAIN_OUT_SOURCE;
        break;
    case PCM9211_DIT_OUT_MUX:
        reg = PCM9211_DIT_CTRL1;
        break;
    case PCM9211_AUX_OUT_MUX:
        reg = PCM9211_AUX_OUT_SOURCE;
        break;
    default:
        return -EINVAL;
    }

    ret = read8(reg, &val);
    if (ret)
    {
        Log.error(F("Failed to read selected source: %d\n"), ret);
        return ret;
    }

    port = (val & PCM9211_XXSSRC_MASK) >> PCM9211_MUX_XXSSRC_SHIFT;

    if (biphase && port == PCM9211_MUX_SRC_AUTO)
    {
        port = this->_readDirLocked() ? PCM9211_MUX_SRC_DIR : PCM9211_MUX_SRC_ADC;
    }

    return port;
}

// MPIO GPIOs configuration and I/O
int PCM9211::mpioMode(uint8_t port, uint8_t pin, uint8_t mode)
{
    uint8_t reg;
    uint8_t mask;
    uint8_t shift;

    int ret;

    if (pin < PCM9211_MPIO_MPx0 || pin > PCM9211_MPIO_MPx3)
    {
        return -EINVAL;
    }

    switch (port)
    {
    case PCM9211_MPIO_A:
        reg = PCM9211_MPIO_A_FLAGS;
        mask = PCM9211_MPAxSEL_MASK(pin);
        shift = PCM9211_MPAxSEL_SHIFT(pin);
        break;
    case PCM9211_MPIO_B:
        reg = PCM9211_MPIO_B_MPIO_C_FLAGS;
        mask = PCM9211_MPBxSEL_MASK(pin);
        shift = PCM9211_MPBxSEL_SHIFT(pin);
        break;
    case PCM9211_MPIO_C:
        reg = PCM9211_MPIO_B_MPIO_C_FLAGS;
        mask = PCM9211_MPCxSEL_MASK(pin);
        shift = PCM9211_MPCxSEL_SHIFT(pin);
        break;

    default:
        return -EINVAL;
    }

    ret = updateRegister(reg, mask, (mode > PCM9211_MPIO_DIR_FLAGS) << shift);
    if (ret)
    {
        Log.error(F("Failed to update mpio function selection: %d\n"), ret);
        return ret;
    }

    if (mode > PCM9211_MPIO_DIR_FLAGS)
    {
        switch (port)
        {
        case PCM9211_MPIO_A:
            reg = PCM9211_MPIO_A_B_DIR;
            mask = PCM9211_MPAxDIR_MASK(pin);
            shift = PCM9211_MPAxDIR_SHIFT(pin);
            break;
        case PCM9211_MPIO_B:
            reg = PCM9211_MPIO_A_B_DIR;
            mask = PCM9211_MPBxDIR_MASK(pin);
            shift = PCM9211_MPBxDIR_SHIFT(pin);
            break;
        case PCM9211_MPIO_C:
            reg = PCM9211_MPIO_C_DIR;
            mask = PCM9211_MPCxDIR_MASK(pin);
            shift = PCM9211_MPCxDIR_SHIFT(pin);
            break;

        default:
            return -EINVAL;
        }

        ret = updateRegister(reg, mask, (mode - 1) << shift);
        if (ret)
        {
            Log.error(F("Failed to update mpio gpio direction: %d\n"), ret);
            return ret;
        }
    }

    return ret;
}

int PCM9211::mpioFlag(uint8_t port, uint8_t pin, uint8_t flag)
{
    uint8_t reg;

    int ret;

    if (pin < PCM9211_MPIO_MPx0 || pin > PCM9211_MPIO_MPx3)
    {
        return -EINVAL;
    }

    switch (port)
    {
    case PCM9211_MPIO_A:
        reg = (pin > PCM9211_MPIO_MPx1) ? PCM9211_MPIO_A3_A2_OUT_FLAG : PCM9211_MPIO_A1_A0_OUT_FLAG;
        break;
    case PCM9211_MPIO_B:
        reg = (pin > PCM9211_MPIO_MPx1) ? PCM9211_MPIO_B3_B2_OUT_FLAG : PCM9211_MPIO_B1_B0_OUT_FLAG;
        break;
    case PCM9211_MPIO_C:
        reg = (pin > PCM9211_MPIO_MPx1) ? PCM9211_MPIO_C3_C2_OUT_FLAG : PCM9211_MPIO_C1_C0_OUT_FLAG;
        break;

    default:
        return -EINVAL;
    }

    ret = updateRegister(reg, PCM9211_MPIO_ABCx_FLAG_MASK(pin),
                         flag << PCM9211_MPIO_ABCx_FLAG_SHIFT(pin));
    if (ret)
    {
        Log.error(F("Failed to update mpio flag: %d\n"), ret);
        return ret;
    }

    return ret;
}

uint8_t PCM9211::readMpio(uint8_t port, uint8_t pin)
{
    uint8_t reg;
    uint8_t mask;
    uint8_t shift;
    uint8_t value;

    int ret;

    switch (port)
    {
    case PCM9211_MPIO_A:
        reg = PCM9211_MPIO_A_B_DATA_IN;
        mask = PCM9211_MPAxDATA_MASK(pin);
        shift = PCM9211_MPAxDATA_SHIFT(pin);
        break;
    case PCM9211_MPIO_B:
        reg = PCM9211_MPIO_A_B_DATA_IN;
        mask = PCM9211_MPBxDATA_MASK(pin);
        shift = PCM9211_MPBxDATA_SHIFT(pin);
        break;
    case PCM9211_MPIO_C:
        reg = PCM9211_MPIO_C_DATA_IN;
        mask = PCM9211_MPCxDATA_MASK(pin);
        shift = PCM9211_MPCxDATA_SHIFT(pin);
        break;

    default:
        return -EINVAL;
    }

    ret = read8(reg, &value);
    if (ret)
    {
        Log.error(F("Failed to update mpio gpio direction: %d\n"), ret);
        return 0;
    }

    return (value & mask) >> shift;
}

uint8_t PCM9211::readMpio(uint8_t port)
{
    uint8_t reg;
    uint8_t mask;
    uint8_t shift;
    uint8_t value;

    int ret;

    switch (port)
    {
    case PCM9211_MPIO_A:
        reg = PCM9211_MPIO_A_B_DATA_IN;
        mask = PCM9211_MPA_DATA_MASK;
        shift = PCM9211_MPA_DATA_SHIFT;
        break;
    case PCM9211_MPIO_B:
        reg = PCM9211_MPIO_A_B_DATA_IN;
        mask = PCM9211_MPB_DATA_MASK;
        shift = PCM9211_MPB_DATA_SHIFT;
        break;
    case PCM9211_MPIO_C:
        reg = PCM9211_MPIO_C_DATA_IN;
        mask = PCM9211_MPC_DATA_MASK;
        shift = PCM9211_MPC_DATA_SHIFT;
        break;

    default:
        return -EINVAL;
    }

    ret = read8(reg, &value);
    if (ret)
    {
        Log.error(F("Failed to update mpio gpio direction: %d\n"), ret);
        return 0;
    }

    return (value & mask) >> shift;
}

int PCM9211::writeMpio(uint8_t port, uint8_t pin, uint8_t value)
{
    uint8_t reg;
    uint8_t mask;
    uint8_t shift;

    int ret;

    switch (port)
    {
    case PCM9211_MPIO_A:
        reg = PCM9211_MPIO_A_B_DATA_OUT;
        mask = PCM9211_MPAxDATA_MASK(pin);
        shift = PCM9211_MPAxDATA_SHIFT(pin);
        break;
    case PCM9211_MPIO_B:
        reg = PCM9211_MPIO_A_B_DATA_OUT;
        mask = PCM9211_MPBxDATA_MASK(pin);
        shift = PCM9211_MPBxDATA_SHIFT(pin);
        break;
    case PCM9211_MPIO_C:
        reg = PCM9211_MPIO_C_DATA_OUT;
        mask = PCM9211_MPCxDATA_MASK(pin);
        shift = PCM9211_MPCxDATA_SHIFT(pin);
        break;

    default:
        return -EINVAL;
    }

    ret = updateRegister(reg, mask, value << shift);
    if (ret)
    {
        Log.error(F("Failed to update mpio gpio direction: %d\n"), ret);
        return ret;
    }

    return ret;
}

int PCM9211::writeMpio(uint8_t port, uint8_t value)
{
    uint8_t reg;
    uint8_t mask;
    uint8_t shift;

    int ret;

    switch (port)
    {
    case PCM9211_MPIO_A:
        reg = PCM9211_MPIO_A_B_DATA_OUT;
        mask = PCM9211_MPA_DATA_MASK;
        shift = PCM9211_MPA_DATA_SHIFT;
        break;
    case PCM9211_MPIO_B:
        reg = PCM9211_MPIO_A_B_DATA_OUT;
        mask = PCM9211_MPB_DATA_MASK;
        shift = PCM9211_MPB_DATA_SHIFT;
        break;
    case PCM9211_MPIO_C:
        reg = PCM9211_MPIO_C_DATA_OUT;
        mask = PCM9211_MPC_DATA_MASK;
        shift = PCM9211_MPC_DATA_SHIFT;
        break;

    default:
        return -EINVAL;
    }

    ret = updateRegister(reg, mask, value << shift);
    if (ret)
    {
        Log.error(F("Failed to update mpio gpio direction: %d\n"), ret);
        return ret;
    }

    return ret;
}

/*
 * Library Private Functions
 */
int PCM9211::_init(uint32_t rate, uint8_t format, uint8_t mpio_a, uint8_t mpio_b, uint8_t mpio_c)
{
    int ret;
    uint8_t value;
    
    if (this->sysclk > PCM9211_MAX_SYSCLK)
    {
        Log.error(F("XTI clock rate (%lu) exceeds supported max %u\n"),
                  this->sysclk, PCM9211_MAX_SYSCLK);
        return -EINVAL;
    }

    if (this->_rstPin > 0)
    {
        Log.verbose(F("Set RST pin, specified (%d)\n"), this->_rstPin);

        pinMode(_rstPin, OUTPUT);
        digitalWrite(_rstPin, HIGH);
    }

    // We might have a shared reset, be aware!
    reset(true);

    // IRQ
    if (this->_irq0Pin > 0)
    {
        Log.verbose(F("Set IRQ0 pin, specified (%d)\n"), this->_irq0Pin);

        pinMode(_irq0Pin, INPUT_PULLUP);

        ret = digitalPinToInterrupt(_irq0Pin);
        if (ret == NOT_AN_INTERRUPT)
        {
            Log.error(F("Failed to request irq: %d\n"), ret);
            return -EINVAL;
        }

#if defined(ARDUINO_ARCH_MEGAAVR) || defined(ARDUINO_ARCH_SAMD)
        // Attach IRQ to a static method here, then pass event to callback
        attachInterruptParam(_irq0Pin, pcm9211InterruptHandler, this->_irq0Polarity ? RISING : FALLING, this);
        this->_irqAttached = true;

#elif defined(ARDUINO_ARCH_ESP8266) || defined(ARDUINO_ARCH_ESP32) || defined(ARDUINO_ARCH_STM32)
        attachInterrupt(_irq0Pin, std::bind(&PCM9211::processIRQ, this), this->_irq0Polarity ? RISING : FALLING);
        this->_irqAttached = true;
#else
#warning "Usupported platform, you have to manually attach the interrupt"
#if defined(ARDUINO_ARCH_AVR)
#warning "See: https://github.com/arduino/ArduinoCore-avr/issues/85"
#elif defined(ARDUINO_ARCH_SAMD)
#warning "See: https://github.com/arduino/ArduinoCore-samd/pull/667"
#endif
#endif

        /* Set interrupt to use positive polarity */
        ret = updateRegister(PCM9211_INT_POLARITY,
                             PCM9211_INT0_POLARITY_POS_MASK,
                             _irq0Polarity ? PCM9211_INT0_POLARITY_POS_MASK : 0);
        if (ret)
        {
            Log.error(F("Failed to configure int0 polarity: %d\n"), ret);
            return ret;
        }

        // Unmap NPCM, DTS, Burst Preamble and Fs change interrupt
        ret = this->setIRQ0(PCM9211_ERROR_INT0_ERROR, this->_irq0Polarity,
                            ~(PCM9211_INT0_MNPCM0_MASK | PCM9211_INT0_MDTSCD0_MASK |
                              PCM9211_INT0_MPCRNW0_MASK | PCM9211_INT0_MFSCHG0_MASK));
        if (ret)
        {
            Log.error(F("Failed to unmask interrupt causes: %d\n"), ret);
            return ret;
        }
    }

    // Set IRQ1 as hi-Z
    ret = this->setIRQ1(PCM9211_NPCM_INT1_HIZ, 0, 0xFF);
    if (ret)
    {
        Log.error(F("Failed to setup IRQ1 pinmux: %d\n"), ret);
        return ret;
    }

    // Pinmux

    ret = mpoPinmux(PCM9211_MPOxSEL_TXOUT, PCM9211_MPOxSEL_VOUT);
    if (ret)
    {
        Log.error(F("Failed to setup MPO pinmux: %d\n"), ret);
        return ret;
    }

    ret = mpioPinmux(mpio_a, mpio_b, mpio_c);
    if (ret)
    {
        Log.error(F("Failed to setup MPIO pinmux: %d\n"), ret);
        return ret;
    }

    // ADC Clocks and rates
    this->_adcMode = PCM9211_ADC_SLAVE;
    this->_adcRate = rate;
    this->_adcFormat = format;
    this->_dirFormat = format;

    //  Configure ADC Clocks
    ret = _adcClockConfig(this->_adcMode, this->_adcRate);
    if (ret)
    {
        Log.error(F("Failed to setup XTI dividers for ADC: %d\n"), ret);
        return ret;
    }

    // Configure DIR and ADC Format
    ret = _setFormat(this->_adcFormat, this->_dirFormat);
    if (ret)
    {
        Log.error(F("Failed to setup DIR or ADC data format: %d\n"), ret);
        return ret;
    }

    // TODO - Configure DIR

    /* Enable DTSCD detection */
    ret = updateRegister(PCM9211_NON_PCM_DEF,
                         PCM9211_NON_PCM_DTS_CD_DET_MASK,
                         PCM9211_NON_PCM_DTS_CD_DET_MASK);
    if (ret)
    {
        Log.error(F("Failed to enable DTSCD detection: %d\n"), ret);
        return ret;
    }

    /* Read initial sampling rate and npcm state */
    this->getDirRate(true);
    ret = read8(PCM9211_INT0_OUT, &value);
    if (ret)
    {
        Log.error(F("Failed to read int0 cause: %d\n"), ret);
        return ret;
    }
    this->_npcmState = value;

    return ret;
}

int PCM9211::_adcClockConfig(uint8_t adcMode, uint32_t adcRate)
{
    int ret = 0;

    uint32_t sclk = 0;
    uint16_t ratio;
    size_t i;

    switch (adcMode)
    {
    case PCM9211_ADC_MASTER_512:
        sclk = 512 * adcRate;
        break;
    case PCM9211_ADC_MASTER_256:
        sclk = 256 * adcRate;
        break;
    case PCM9211_ADC_SLAVE_EXTERNAL:
        // TODO - find a way to specify sysclk for external ADC
    case PCM9211_ADC_SLAVE:
        sclk = this->sysclk;
        break;
    default:
        Log.error(F("Rate %d unsupported.\n"), adcRate);
        return -EINVAL;
    }

    /* Systemclock setup */
    ratio = this->sysclk / sclk;
    for (i = 0; i < PCM9211_NUM_SCK_RATIOS; i++)
    {
        if (pcm9211_sck_ratios[i] == ratio)
            break;
    }
    if (i == PCM9211_NUM_SCK_RATIOS)
    {
        Log.error(F("SCK divider %d is not supported\n"), ratio);
        return -EINVAL;
    }
    ret = updateRegister(PCM9211_XTI_SCLK_FREQ,
                         PCM9211_XTI_XSCK_MASK, i << PCM9211_XTI_XSCK_SHIFT);
    if (ret)
    {
        Log.error(F("Failed to configure SCK divider: %d\n"), ret);
        return ret;
    }

    /* Bitclock setup */
    // BCLK is always 64 * FS
    ratio = this->sysclk / (64 * adcRate);
    for (i = 0; i < PCM9211_NUM_BCK_RATIOS; i++)
    {
        if (pcm9211_bck_ratios[i] == ratio)
            break;
    }
    if (i == PCM9211_NUM_BCK_RATIOS)
    {
        Log.error(F("BCK divider %d is not supported\n"), ratio);
        return -EINVAL;
    }
    ret = updateRegister(PCM9211_XTI_SCLK_FREQ,
                         PCM9211_XTI_BCK_MASK, i << PCM9211_XTI_BCK_SHIFT);
    if (ret)
    {
        Log.error(F("Failed to configure BCK divider: %d\n"), ret);
        return ret;
    }

    /* Frameclock setup */
    ratio = this->sysclk / this->_adcRate;
    for (i = 0; i < PCM9211_NUM_LRCK_RATIOS; i++)
    {
        if (pcm9211_lrck_ratios[i] == ratio)
            break;
    }
    if (i == PCM9211_NUM_LRCK_RATIOS)
    {
        Log.error(F("LRCK divider %d is not supported\n"), ratio);
        return -EINVAL;
    }

    ret = updateRegister(PCM9211_XTI_SCLK_FREQ,
                         PCM9211_XTI_LRCK_MASK,
                         i << PCM9211_XTI_LRCK_SHIFT);
    if (ret)
    {
        Log.error(F("Failed to configure LRCK divider: %d\n"), ret);
        return ret;
    }

    // Set ADC clock source to XTI
    ret = updateRegister(PCM9211_ADC_CTRL1,
                         PCM9211_ADCLK_MASK, PCM9211_ADCLK_XTI << PCM9211_ADCLK_SHIFT);
    if (ret)
    {
        Log.error(F("Failed to configure ADC XXXfs mode: %d\n"), ret);
        return ret;
    }

    return ret;
}

int PCM9211::_setFormat(uint8_t adcFormat, uint8_t dtiFormat)
{
    uint32_t adfmt, dirfmt;
    int ret;

    /* Configure format DIR block, if main output source is
     * set to AUTO the output port may switch between DIR and ADC at any time
     */
    switch (dtiFormat)
    {
    case PCM9211_FMT_I2S:
        dirfmt = PCM9211_DIR_FMT_I2S;
        break;
    case PCM9211_FMT_RIGHT_J:
        dirfmt = PCM9211_DIR_FMT_RIGHT_J;
        break;
    case PCM9211_FMT_LEFT_J:
        dirfmt = PCM9211_DIR_FMT_LEFT_J;
        break;
    default:
        Log.error(F("Unsupported format\n"));
        return -EINVAL;
    }
    ret = updateRegister(PCM9211_DIR_OUT_FMT,
                         PCM9211_DIR_FMT_MASK, dirfmt << PCM9211_DIR_FMT_SHIFT);
    if (ret)
    {
        Log.error(F("Failed to update DIR format: %d\n"), ret);
        return ret;
    }

    // Configure format for ADC block
    switch (adcFormat)
    {
    case PCM9211_FMT_I2S:
        adfmt = PCM9211_ADFMT_I2S;
        break;
    case PCM9211_FMT_RIGHT_J:
        adfmt = PCM9211_ADFMT_RIGHT_J;
        break;
    case PCM9211_FMT_LEFT_J:
        adfmt = PCM9211_ADFMT_LEFT_J;
        break;
    default:
        Log.error(F("Unsupported format\n"));
        return -EINVAL;
    }
    ret = updateRegister(PCM9211_ADC_CTRL2,
                         PCM9211_ADFMT_MASK, adfmt << PCM9211_ADFMT_SHIFT);
    if (ret)
    {
        Log.error(F("Failed to update ADC format: %d\n"), ret);
        return ret;
    }

    return ret;
}

int PCM9211::_readDirRate()
{
    uint8_t val;
    int ret;

    ret = read8(PCM9211_BIPHASE_INFO, &val);
    if (ret)
    {
        Log.error(F("Failed to read biphase information: %d\n"), ret);
        return -EIO;
    }

    if ((val & PCM9211_BIPHASE_SFSST_MASK))
    {
        Log.verbose(F("Biphase Fs calculation not locked\n"));
        return 0;
    }

    return pcm_biphase_rates[(val & PCM9211_BIPHASE_SFSOUT_MASK) >> PCM9211_BIPHASE_SFSOUT_SHIFT];
}

int PCM9211::_readDirLocked()
{
    uint8_t val;
    int ret;

    ret = read8(PCM9211_BIPHASE_INFO, &val);
    if (ret)
    {
        Log.error(F("Failed to read biphase information: %d\n"), ret);
        return -EIO;
    }

    return (val & PCM9211_BIPHASE_SFSST_MASK) == 0;
}

int PCM9211::_readBurstPreamble()
{
    uint8_t reg = PCM9211_PC_BUF0;

    if (!i2c_dev->write_then_read(&reg, 1, this->_burstPreamble, 4, true))
    {
        Log.error(F("Failed to read burst preamble\n"));
        return -EIO;
    }

    Log.verbose(F("Burst preamble: 0x%02x 0x%02x 0x%02x 0x%02x\n"),
                this->_burstPreamble[0], this->_burstPreamble[1],
                this->_burstPreamble[2], this->_burstPreamble[3]);

    return 0;
}

/*
 * I2C helper methods
 */
int PCM9211::updateRegister(uint8_t reg, uint8_t mask, uint8_t value, uint8_t *buffer)
{
    uint8_t data;
    int ret;

    ret = read8(reg, &data);
    if (ret)
    {
        Log.error(F("Could not read from device: %d\n"), ret);
        return ret;
    }

    data = (data & ~mask) | (value & mask);

    // Store the new value into the assigned variable
    if (buffer != nullptr)
    {
        *buffer = data;
    }
    ret = write8(reg, data);
    if (ret)
    {
        Log.error(F("Could not write from device: %d\n"), ret);
        return ret;
    }

    return ret;
}

int PCM9211::read8(uint8_t reg, uint8_t *buffer)
{
    // send 1 byte, read 1 byte
    return readArray(reg, buffer, 1);
}

int PCM9211::write8(uint8_t reg, uint8_t val)
{
    uint8_t buffer[2];

    buffer[0] = reg;
    buffer[1] = val;

    return i2c_dev->write(buffer, 2) ? 0 : -EIO;
}

int PCM9211::readArray(uint8_t reg, uint8_t *buffer, size_t length)
{
    // send 1 byte, reset i2c, read n bytes
    bool success = i2c_dev->write_then_read(&reg, 1, buffer, length, true);
    return success ? 0 : -EIO;
}
