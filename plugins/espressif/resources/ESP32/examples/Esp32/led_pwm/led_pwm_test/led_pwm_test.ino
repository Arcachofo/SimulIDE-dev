
#define PWMPIN 17
#define LOW_SPEED_PWMPIN 16

// ESP32 LEDC low-speed timer 0 configuration and counter registers.
#define LEDC_LSTIMER0_CONF  (*(volatile uint32_t *)0x3FF59160)
#define LEDC_LSCH1_CONF0    (*(volatile uint32_t *)0x3FF590B4)
#define LEDC_LSCH1_DUTY     (*(volatile uint32_t *)0x3FF590BC)
#define GPIO_FUNC16_OUT_SEL (*(volatile uint32_t *)0x3FF44570)

int duty = 0;

void configureLowSpeedTimer()
{
  // RC_FAST_CLK is 8 MHz. With a 13-bit resolution and divider 250,000,
  // the low-speed timer runs at 1 Hz. PARA_UP applies the configuration and
  // RESET starts the timer from phase zero. Low-speed channel 1 uses this
  // timer and outputs a fixed 50% duty waveform on GPIO16.
  const uint32_t divider = 250000;
  LEDC_LSTIMER0_CONF = (divider << 5) | (1U << 25) | (1U << 26) |
                       (1U << 24) | 13U;

  pinMode( LOW_SPEED_PWMPIN, OUTPUT );
  LEDC_LSCH1_CONF0 = (1U << 2); // Enable channel output, select timer 0.
  LEDC_LSCH1_DUTY = 4096U << 4; // 4096/8192 = 50% duty.
  // Route LEDC low-speed channel 1 (signal 80) to GPIO16; bit 10 selects
  // GPIO_ENABLE_REG for output enable, set by pinMode above.
  GPIO_FUNC16_OUT_SEL = 80U | (1U << 10);
}

void setup()
{
  pinMode( PWMPIN, OUTPUT );
  configureLowSpeedTimer();
}

void loop() 
{
  for( int i=0; i<256; i++ ){
    //duty = (1048575*i)/100;
    duty = i;
    analogWrite( PWMPIN, duty );
    delay( 10 );
  }
  for( int i=0; i<256; i++ ){
    //duty = (1048575*(100-i))/100;
    duty = 255-i;
    analogWrite( PWMPIN, duty );
    delay( 10 );
  }
}
