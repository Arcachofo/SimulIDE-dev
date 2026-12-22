


volatile uint32_t MyData = 1; // Parameter used for callback is arbitrarily a pointer to uint32_t, it could be of other type.
volatile uint32_t datA = 1<<13;

volatile bool toggle = false;


// Every second, print on serial MyData. And increment it.
void Update_IT_callback(volatile uint32_t* data)
{
  //Serial.println(*data);
  *data = *data + 1;
  GPIOC->ODR = (*data & 1) << 13;

  toggle = !toggle;
  digitalWrite( PA12, toggle );
}

void setup()
{
  pinMode(PA12, OUTPUT);
  pinMode(PA13, OUTPUT);
  pinMode(PC13, OUTPUT);

  int channel = 3;

  HardwareTimer *Timer3 = new HardwareTimer( TIM3 );

//Timer3->setMode( channel, TIMER_OUTPUT_COMPARE_PWM1, 0 );
  Timer3->setMode( channel, TIMER_OUTPUT_COMPARE_ACTIVE, PB_0_ALT1 );
  Timer3->setCaptureCompare( channel, 5000 );

  Timer3->setPrescaleFactor( 10 );
  Timer3->setOverflow( 10000, TICK_FORMAT ); // 1 Hz
  Timer3->attachInterrupt(std::bind(Update_IT_callback, &MyData)); // bind argument to callback: When Update_IT_callback is called MyData will be given as argument

  Timer3->resume();
}

void loop()
{
  digitalWrite(PB1, HIGH);   // turn the LED on (HIGH is the voltage level)
  delay( 500 );
  digitalWrite(PB1, LOW);    // turn the LED off by making the voltage LOW
  delay( 500 );
}

