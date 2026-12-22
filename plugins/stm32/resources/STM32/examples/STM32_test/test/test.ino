
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_PCD8544.h>

#include <LiquidCrystal_AIP31068_I2C.h>


volatile uint32_t MyData = 1; // Parameter used for callback is arbitrarily a pointer to uint32_t, it could be of other type.
volatile uint32_t datA = 1<<13;

volatile bool toggle = false;

//SPIClass SPI_1(PA7, PA6, PA5 );
Adafruit_PCD8544 display = Adafruit_PCD8544( /*PB12, PA8,*/ PB10, PA4, PB2);

LiquidCrystal_AIP31068_I2C lcd( 0x3E, 16, 2 );

// Every second, print on serial MyData. And increment it.
void Update_IT_callback(volatile uint32_t* data)
{
  //Serial.println(*data);
  *data = *data + 1;
  GPIOC->ODR = (*data & 1) << 13;
}

void pinChangeCallBack(void)
{
  toggle = !toggle;
  digitalWrite( PA12, toggle );
}

// the setup function runs once when you press reset or power the board
void setup()
{
  pinMode(PB1, OUTPUT);
  pinMode(PB2, OUTPUT);
  pinMode(PB10, OUTPUT);
  pinMode(PA4, OUTPUT);
  pinMode(PA12, OUTPUT);

  //SPI_1.begin(); // Enable the SPI_3 instance with default SPISsettings
  //SPI_1.beginTransaction( SPISettings(14000000, MSBFIRST, SPI_MODE0) ); // Configure the SPI_3 instance with other settings
  //SPI_1.transfer(0x52); // Transfers data to the first device
  //delay( 100 );
  //SPI_1.end(); //SPI_3 instance is disabled

  Serial.begin(9600);
  Serial.println("Serial test");

  attachInterrupt( PB3, pinChangeCallBack, GPIO_MODE_IT_RISING );

  //TIM3_ARR = 10;
  //TIM3_CR1 = 1;

  int channel = 3;

  // Instantiate HardwareTimer object. Thanks to 'new' instanciation, HardwareTimer is not destructed when setup() function is finished.
  HardwareTimer *Timer3 = new HardwareTimer( TIM3 );

//Timer3->setMode( channel, TIMER_OUTPUT_COMPARE_PWM1, 0 );
  Timer3->setMode( channel, TIMER_OUTPUT_COMPARE_ACTIVE, PB_0_ALT1 );
  Timer3->setCaptureCompare( channel, 5000 );

  Timer3->setPrescaleFactor( 10 );
  Timer3->setOverflow( 10000, TICK_FORMAT ); // 1 Hz
  Timer3->attachInterrupt(std::bind(Update_IT_callback, &MyData)); // bind argument to callback: When Update_IT_callback is called MyData will be given as argument
  Timer3->resume();

  display.begin();
  // draw rectangles
  display.display();
  delay(500);
  display.clearDisplay();
  testdrawrect();
  delay(1000);
  display.clearDisplay();
  delay(100);

  lcd.init();
  lcd.setCursor(3,0);
  lcd.print("Hello, world!");
  delay( 100 );

}

// the loop function runs over and over again forever
void loop()
{
  digitalWrite(PB1, HIGH);   // turn the LED on (HIGH is the voltage level)
  //HAL_Delay(500);
  delay( 187 );
  digitalWrite(PB1, LOW);    // turn the LED off by making the voltage LOW
  //HAL_Delay(500);
  delay( 187 );
  digitalWrite(PA12, digitalRead( PB3 ) );   
  //datA ^= 1<<13;
  //GPIOA->ODR = datA;     
}

void testdrawrect(void) {
  for (int16_t i=0; i<display.height()/2; i+=2) {
    display.drawRect(i, i, display.width()-2*i, display.height()-2*i, BLACK);
    display.display();
  }
}
