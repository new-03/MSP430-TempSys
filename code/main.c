#include "msp430g2553.h"
#include "string.h"
#include "stdio.h"

#define SENSOR  0
#define MOTOR   BIT1
#define BUZZER  BIT0

#define CLOCK   BIT3
#define DATA    BIT5
#define OUTPUT  BIT4
//chan quet Led p1.3, 4, 5, 6
//============================================================
void delay(int ms);

unsigned int ADC10(int chanel);             //CAU HINH VA CHUYEN DOI ADC
void map(unsigned int analog);              //CHUYEN DOI GIA TRI ANALOG SANG NHIET DO

void startTimer();                          //CAU HINH TIMER
void tachSo();                              //LUU GIA TRI NHIET DO VAO BO NHO DEM
void quetLed();                             //DIEU KHIEN LED 7 DOAN

void startPWM();                            //CAU HINH PWM
void setPWM();                              //DIEU KHIEN XUNG PWM

void startUart();                           //CAU HINH UART
void uartWrite(char c);                     //TRUYEN 1 KY TU
void uartWrite_string(const char *s);       //TRUYEN CHUOI KY TU
void uartWrite_Number(unsigned int Number); //TRUYEN SO

void setBuzzer(unsigned int status);        //DIEU KHIEN COI BAO DONG

void AUTO();                                //CHE DO AUTOMATIC
void MAN();                                 //CHE DO MANUAL

//====BIEN TOAN CUC===========================================
char maLed[] = {0xC0, 0xF9, 0xA4, 0xB0, 0x99, 0x92, 0x82, 0xF8, 0x80, 0x90, 0x9C}; 
char buff[] = {10, 0, 0, 0};
int conTro = 0;

unsigned int temp = 0, analog = 0, fanStatus = 0, speedStatus = 0, alarmStatus = 0, mode = 0;
int speed = 0;
char rxbuff[10];
int rxIdx = 0, rxFlag = 0;

int main( void )
{
  // Stop watchdog timer to prevent time out reset
  WDTCTL = WDTPW + WDTHOLD;

  //CAU HINH IO
  P1DIR = BIT3 + BIT4 + BIT5 + BIT6;
  P2DIR = 0xFF;
  P2OUT &= ~BIT0;
  
  startUart();
  startTimer();
  startPWM();
  _BIS_SR(GIE);   // Cho phep ngat toan cuc
  
  uartWrite_string("BAO CAO DO AN VDK - NHOM 14\n");
  
  //Main
  while(1)
  {
    //Xu li
    analog = ADC10(SENSOR)-6; //Xu li sai lech do cam bien
    map(analog);
    
    //Chon che do
    if(rxbuff[0] == 'A' || mode == 0) AUTO();
    if(rxbuff[0] == 'M' || mode == 1) MAN();
    
    //Tinh nang an toan khi qua nhiet - tu tro ve che do AUTO
    if(temp > 80) {rxbuff[0] = 0; mode = 0;} 
    
    //Hien thi len PC
    uartWrite_string("NHIET DO: "); uartWrite_Number(temp);
    uartWrite_string("   -   QUAT: ");
    if(fanStatus == 1) uartWrite_string("ON");
    else uartWrite_string("OFF");
    uartWrite_string("   -   TOC DO: "); uartWrite_Number(speed); uartWrite('%'); 
    uartWrite_string("   -   CHE DO: ");
    if(mode == 0) uartWrite_string("AUTOMATIC");
    else uartWrite_string("MANUAL"); 
    if(alarmStatus == 1) uartWrite_string("    !!"); uartWrite_string("\n");
    
    //Hien thi ra led
    tachSo();
    
    delay(1000);
  }
}


//====NGAT UART===============================================
#pragma vector=USCIAB0RX_VECTOR
__interrupt void USCI_A0_RX(void)
{
  char ch;
  ch = UCA0RXBUF;
  
  if(ch != '\n') rxbuff[rxIdx++] = ch;
  else
  {
    rxbuff[rxIdx] = 0;
    rxIdx = 0;
  }
}

//====NGAT TIMER==============================================
#pragma vector=TIMER0_A0_VECTOR
__interrupt void Timer_0(void)
{
  quetLed();
}

//====CAU HINH ADC============================================
unsigned int ADC10(int chanel)
{
  ADC10CTL0 = SREF_0 + ADC10SHT_2 + ADC10ON + REF2_5V + REFON;
  ADC10AE0 |= (BIT0<<chanel);
  ADC10CTL1 |= (chanel<<12);
  ADC10CTL0 |= ENC + ADC10SC;               // Bat dau bien doi
  while(!(ADC10CTL0 & ADC10IFG));           // Doi bien doi 
  ADC10CTL0 = 0;                            // OFF ADC
  return ADC10MEM;
}

//============================================================
void map(unsigned int analog) 
{
  float Volt = (float)analog * 5.0 / 1023.0;
  float temp1 = Volt * 100.0;
  
  temp = (unsigned int)(temp1);
}


//====PWM=====================================================
void startPWM()
{
  //CAU HINH IO
  P2SEL |= BIT1;
  
  //CAU HINH TIMER CHO PWM
  TA1CTL = TASSEL_2 + ID_0 + MC_1;
  TA1CCR0 = 1000; // f = 1kHz
}

//============================================================
void setPWM(int val)
{
  TA1CCTL1 = CM_0 + CCIS_0 + OUTMOD_7;
  TA1CCR1 = (unsigned long)(val) * 1000 / (unsigned long)(0x3FF);
}


//====UART====================================================
void startUart()
{
  //Cau hinh chan UART
  P1SEL |= BIT1 + BIT2;
  P1SEL2 |= BIT1 + BIT2;
  
  // Thiet lap xung clock SMCLK = 1MHz
  BCSCTL1 = CALBC1_1MHZ; 
  DCOCTL = CALDCO_1MHZ;
  
  // Cau hinh UART
  UCA0CTL0 = 0x00;
  UCA0CTL1 |= UCSSEL_2;    //Chon xung SMCLK
  UCA0BR0 = 104;           // Tra bang UCOS16 = 0, Xac dinh toc do baud 9600
  UCA0BR1 = 0;
  UCA0MCTL |= UCBRS_1;
  UCA0CTL1 &= ~UCSWRST;    // Thiet lap xong, cho phep UART hoat dong
  IE2 |= UCA0RXIE;         // Cho  phep ngat truyen va nhan
}

//============================================================
void uartWrite(char c)
{
  while(!(IFG2&UCA0TXIFG));
  UCA0TXBUF = c;
}

//============================================================
void uartWrite_string(const char *s)
{
  while(*s != '\0')
  {
    uartWrite(*s);
    s++;
  }
}

//============================================================
void uartWrite_Number(unsigned int Number)
{
  char str[5];
  sprintf(str, "%d", Number);
  uartWrite_string(str);
}

//====LED=====================================================
void startTimer()
{
  TA0CTL = TASSEL_2 + ID_3 + MC_1;  //Chon xung SMCLK, chia 8, mode UP
  TA0CCTL0 = CCIE;
  TA0CCR0 = 500;                    //Fck/f = (1MHz/8)/250                                      
}

//============================================================
void tachSo()
{
  buff[1] = temp%10;
  buff[2] = (temp/10)%10;
  buff[3] = temp/100;
}

//============================================================
void quetLed()
{
  P2OUT &= ~OUTPUT;
  for(int i=0; i<8; i++)
  {
    P2OUT &= ~CLOCK;
    if(maLed[buff[conTro]] & (1<<i)) P2OUT |= DATA;
    else P2OUT &= ~DATA;
    P2OUT |= CLOCK;
  }
  
  P1OUT |= (BIT3 + BIT4 + BIT5 + BIT6);
  P2OUT |= OUTPUT;
  P1OUT = ~(1<<(conTro+3));
  
  conTro++;
  if(conTro == 4) conTro = 0;  
}

//====DELAY===================================================
void delay(int ms)
{
  for(int i=0; i<ms; i++) __delay_cycles(1000);
}

//====SET BUZZER==============================================
void setBuzzer(unsigned int status)
{
  if(status == 0) P2OUT &= ~BUZZER;
  else P2OUT |= BUZZER;
}

//====2 CHE DO================================================
void AUTO()
{
  mode = 0;
  
  if(temp < 25) {fanStatus = 0; alarmStatus = 0;}
  if(temp > 25 && temp < 80) {fanStatus = 1; alarmStatus = 0;}
  if(temp > 80) {fanStatus = 1; alarmStatus = 1;}
  
  if(fanStatus == 1)
  {
    setPWM(((unsigned long)analog*1023)/164);
    speed = ((unsigned long)analog*100)/164;
    
    if(speed > 100) speed = 100;
    if((((unsigned long)analog*1023)/164) > 1000) setPWM(1000);
  }
  else 
  {
    setPWM(0);
    speed = 0;
  }
  
  if(alarmStatus == 1)
  {
    setBuzzer(alarmStatus);
    {     
      uartWrite_string("--CANH BAO QUA NHIET--\n");
    }
  }
  else
  {
    setBuzzer(alarmStatus);
  }
}

void MAN()
{
  mode = 1;
  
  //Dieu khien Quat
  if(rxbuff[0] == 'Q' && rxbuff[2] == 'O' && rxbuff[3] == 'N') 
  {
    fanStatus = 1;
    setPWM((unsigned long)speed*0x3FF/100);
  }
  if(rxbuff[0] == 'Q' && rxbuff[2] == 'O' && rxbuff[3] == 'F' && rxbuff[4] == 'F') 
  {
    fanStatus = 0;
    speed = 0;
    setPWM(0);
  }

  //Dieu khien Coi
  if(rxbuff[0] == 'C' && rxbuff[2] == 'O' && rxbuff[3] == 'N') 
  {
    alarmStatus = 1;
    setBuzzer(alarmStatus);
  }
  if(rxbuff[0] == 'C' && rxbuff[2] == 'O' && rxbuff[3] == 'F' && rxbuff[4] == 'F') 
  {
    alarmStatus = 0;
    setBuzzer(alarmStatus);
  }
  
  //Dieu khien Toc do
  if(rxbuff[0] == 'T' && fanStatus == 1)
  {
    speed = 0;
    for(int i=2; i<strlen(rxbuff); i++)
    {
      speed = speed*10 + (rxbuff[i]-'0');
    }
    if(speed>100) speed = 100;
    setPWM((unsigned long)speed*0x3FF/100);
  }
 
}