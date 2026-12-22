#include <Arduino.h>

constexpr uintptr_t DAC_BASE = 0x40007400UL;
constexpr uintptr_t DAC_CR_ADDR = DAC_BASE;
constexpr uintptr_t DAC_DHR12R1_ADDR = DAC_BASE + 0x08;
constexpr uint32_t DAC_CR_EN1 = 1u << 0;

const uint16_t DAC_MAX_VALUE = 4095;
const uint16_t DAC_STEP = 64;
const uint16_t STEP_DELAY_MS = 1;

static inline void writeDac12(uint16_t value)
{
  *reinterpret_cast<volatile uint32_t *>(DAC_DHR12R1_ADDR) = value & 0x0FFF;
}

void setup()
{
  Serial.begin(115200);

  // Enable channel 1 with triggering disabled. In the QEMU DAC model, writes
  // to DHR12R1 then transfer directly to DOR1 and schedule a conversion.
  *reinterpret_cast<volatile uint32_t *>(DAC_CR_ADDR) = DAC_CR_EN1;
  writeDac12(0);

  Serial.println("STM32 DAC MMIO test on PA4");
  Serial.println("Output: repeating 0-to-full-scale triangle ramp");
}

void loop()
{
  for (uint16_t value = 0; value <= DAC_MAX_VALUE; value += DAC_STEP)
  {
    writeDac12(value);
    delay(STEP_DELAY_MS);
  }

  // Include the exact full-scale code, which is not a multiple of DAC_STEP.
  writeDac12(DAC_MAX_VALUE);
  delay(STEP_DELAY_MS);

  for (int16_t value = DAC_MAX_VALUE - (DAC_MAX_VALUE % DAC_STEP);
       value >= 0;
       value -= DAC_STEP)
  {
    writeDac12(value);
    delay(STEP_DELAY_MS);
  }
}
