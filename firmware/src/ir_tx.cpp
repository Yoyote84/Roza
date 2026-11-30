#include "ir_tx.h"
#include <Arduino.h>
#include <climits>
#include <cstdio>
#include <cstring>
#include "driver/rmt_tx.h"
#include "driver/rmt_encoder.h"
#include "esp_err.h"
#include "soc/soc_caps.h"

// IR transmitter on GPIO44. ESP-IDF 5 RMT driver only (driver_ng).
// Do not include driver/rmt.h or call the legacy rmt_driver_* API here.
static constexpr gpio_num_t IR_TX_PIN = GPIO_NUM_44;
static constexpr uint32_t IR_TICK_HZ = 1000000UL;  // 1 RMT tick = 1 microsecond
static constexpr size_t IR_RMT_SYMBOLS = SOC_RMT_MEM_WORDS_PER_CHANNEL;  // 48 symbols: one ESP32-S3 block

static rmt_channel_handle_t irChannel = nullptr;
static rmt_encoder_handle_t irEncoder = nullptr;
static bool installed = false;
static char lastErr[64] = "";
static uint32_t curCarrier = 0;

static void setErr(const char* message) {
  strncpy(lastErr, message ? message : "", sizeof(lastErr) - 1);
  lastErr[sizeof(lastErr) - 1] = '\0';
}

static void setEspErr(const char* operation, esp_err_t err) {
  snprintf(lastErr, sizeof(lastErr), "%s: %s (%d)",
           operation, esp_err_to_name(err), (int)err);
}

// Release only resources allocated by the new RMT driver. The channel number is
// deliberately dynamic: FastLED and Arduino may already own other RMT channels.
static void releaseRmtResources() {
  if (irChannel) {
    // All current sends are synchronous, but flush defensively before deletion.
    (void)rmt_tx_wait_all_done(irChannel, 1000);
    (void)rmt_disable(irChannel);
  }
  if (irEncoder) {
    (void)rmt_del_encoder(irEncoder);
    irEncoder = nullptr;
  }
  if (irChannel) {
    (void)rmt_del_channel(irChannel);
    irChannel = nullptr;
  }
  installed = false;
  curCarrier = 0;
}

static bool applyCarrier(uint32_t hz) {
  if (!irChannel || hz == 0) {
    setErr("invalid RMT carrier");
    return false;
  }
  if (hz == curCarrier) return true;

  rmt_carrier_config_t carrier = {};
  carrier.frequency_hz = hz;
  carrier.duty_cycle = 0.33f;
  carrier.flags.polarity_active_low = false;  // Carrier is active during mark (logic high).
  carrier.flags.always_on = false;

  const esp_err_t err = rmt_apply_carrier(irChannel, &carrier);
  if (err != ESP_OK) {
    setEspErr("rmt_apply_carrier", err);
    return false;
  }
  curCarrier = hz;
  return true;
}

bool irTxReady() { return installed && irChannel && irEncoder; }
const char* irTxError() { return lastErr; }

bool irTxBegin() {
  if (irTxReady()) return true;
  setErr("");
  releaseRmtResources();

  rmt_tx_channel_config_t channelConfig = {};
  channelConfig.clk_src = RMT_CLK_SRC_DEFAULT;
  channelConfig.gpio_num = IR_TX_PIN;
  channelConfig.mem_block_symbols = IR_RMT_SYMBOLS;
  channelConfig.resolution_hz = IR_TICK_HZ;
  channelConfig.trans_queue_depth = 1;
  channelConfig.flags.invert_out = false;
  channelConfig.flags.with_dma = false;
  channelConfig.flags.init_level = 0;

  esp_err_t err = rmt_new_tx_channel(&channelConfig, &irChannel);
  if (err != ESP_OK) {
    setEspErr("rmt_new_tx_channel", err);
    releaseRmtResources();
    return false;
  }

  rmt_copy_encoder_config_t encoderConfig = {};
  err = rmt_new_copy_encoder(&encoderConfig, &irEncoder);
  if (err != ESP_OK) {
    setEspErr("rmt_new_copy_encoder", err);
    releaseRmtResources();
    return false;
  }

  // Set a safe default carrier before enabling the channel. The frequency is
  // changed per protocol later with rmt_apply_carrier(), while the channel is idle.
  rmt_carrier_config_t carrier = {};
  carrier.frequency_hz = 38000;
  carrier.duty_cycle = 0.33f;
  carrier.flags.polarity_active_low = false;
  carrier.flags.always_on = false;
  err = rmt_apply_carrier(irChannel, &carrier);
  if (err != ESP_OK) {
    setEspErr("rmt_apply_carrier", err);
    releaseRmtResources();
    return false;
  }

  err = rmt_enable(irChannel);
  if (err != ESP_OK) {
    setEspErr("rmt_enable", err);
    releaseRmtResources();
    return false;
  }

  installed = true;
  curCarrier = 38000;
  return true;
}

void irTxEnd() {
  releaseRmtResources();
}

// Durations in IrSignal are microseconds. The channel is configured for 1 MHz,
// so the values can be copied directly to the 15-bit duration fields.
bool irTxSend(const IrSignal& signal) {
  if (!irTxReady()) {
    setErr("RMT channel not installed");
    return false;
  }
  if (signal.n == 0 || signal.n > IR_MAX_DUR) {
    setErr("invalid IR signal length");
    return false;
  }

  const uint32_t carrierHz = signal.carrierHz ? signal.carrierHz : 38000U;
  if (!applyCarrier(carrierHz)) return false;

  static rmt_symbol_word_t symbols[(IR_MAX_DUR + 1) / 2];
  const size_t symbolCount = (signal.n + 1U) / 2U;

  for (size_t i = 0; i < signal.n; ++i) {
    if (signal.dur[i] == 0 || signal.dur[i] > 32767U) {
      setErr("IR duration outside RMT 15-bit range");
      return false;
    }
  }

  for (size_t i = 0; i < symbolCount; ++i) {
    const size_t durationIndex = i * 2U;
    rmt_symbol_word_t& symbol = symbols[i];
    symbol = {};
    symbol.level0 = 1;  // Mark: carrier enabled.
    symbol.duration0 = signal.dur[durationIndex];
    symbol.level1 = 0;  // Space: carrier disabled.
    symbol.duration1 = (durationIndex + 1U < signal.n)
                         ? signal.dur[durationIndex + 1U]
                         : 0U;
  }

  rmt_transmit_config_t transmitConfig = {};
  transmitConfig.loop_count = 0;
  transmitConfig.flags.eot_level = 0;  // Keep the IR LED off between frames.

  uint64_t frameUs = 0;
  for (size_t i = 0; i < signal.n; ++i) frameUs += signal.dur[i];
  const uint64_t timeout64 = (frameUs + 999U) / 1000U + 1000U;
  const int timeoutMs = timeout64 > (uint64_t)INT_MAX
                          ? INT_MAX
                          : (int)timeout64;

  const uint8_t repeats = signal.repeats ? signal.repeats : 1;
  for (uint8_t repeat = 0; repeat < repeats; ++repeat) {
    // Explicit reset makes repeated copy-encoder transactions independent.
    esp_err_t err = rmt_encoder_reset(irEncoder);
    if (err != ESP_OK) {
      setEspErr("rmt_encoder_reset", err);
      return false;
    }

    err = rmt_transmit(irChannel, irEncoder, symbols,
                       symbolCount * sizeof(symbols[0]), &transmitConfig);
    if (err != ESP_OK) {
      setEspErr("rmt_transmit", err);
      return false;
    }

    err = rmt_tx_wait_all_done(irChannel, timeoutMs);
    if (err != ESP_OK) {
      setEspErr("rmt_tx_wait_all_done", err);
      return false;
    }

    if (repeat + 1U < repeats && signal.gapMs) delay(signal.gapMs);
  }

  setErr("");
  return true;
}
