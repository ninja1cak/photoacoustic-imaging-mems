// These variables store the flash pattern
// and the current state of the LED


const byte ledPin1 =  9;      // the number of the LED pin
byte ledState1 = LOW;             // ledState used to set the LED

//const float blink_Hz = 21000; // 10 Hz
 float blink_Hz =13000;
 float duty = 50;
 int Status;

// at the maximum 70hz, this will introduce an error on the order of .007% - more than accurate enough
unsigned long halfCycle_us = (unsigned long) (1000000.0 / blink_Hz *50/100); //1000000
unsigned long halfCycle_us_off = (unsigned long) (1000000.0 / blink_Hz *50/100); //1000000

unsigned long prev_us;

unsigned long start_count_us;
byte countCycles = 0;

String ch;
String received;
String f;
String d;
String Stat;
int R=0;
int t;


void rSerial()
{
while (Serial.available()) {
  delay(1);
   if (Serial.available() > 0) {
   char c = Serial.read();
   received +=c;
   }  
  }
if (received.length()>0){
ch = received;
R =ch.toFloat();
   } 
  received = "";
}

void dSerial()
{
  
String name = "123, 2222, 12312,cc12c ";
name = ch;
String array[50];
int r=0;
int t=0;
  
for(int i=0;i<name.length();i++)
{
  if(name[i] == ' ' || name[i] == ',')
  {
    if (i-r > 1)
    {
      array[t] = name.substring(r,i);
      t++;
    }
    r = (i+1);
  }
}
f = array[0];
d = array[1];
Stat = array[2];
  blink_Hz = f.toFloat();
  duty = d.toFloat();
  Status=Stat.toFloat()/10;
 Serial.print("frek = ");
  Serial.println(blink_Hz);
  Serial.print("duty = ");
  Serial.println(duty);
  Serial.println(Status); 
  halfCycle_us = (unsigned long) (1000000.0 / blink_Hz *duty/100); //1000000
halfCycle_us_off = (unsigned long) (1000000.0 / blink_Hz *(100-duty)/100); //1000000
}

void setup()
{
 // set the digital pin as output:
// pinMode(ledPin1, OUTPUT);     
// pinMode(13, OUTPUT);
 Serial.begin(115200);
      // DDRB= B00100000; //13
  DDRB= B00000010;
// open the serial port at 9600 bps: 
 prev_us = micros();
 start_count_us = micros();
 t=0;
// rSerial();
 //dSerial();
}

void loop()
{
if (Serial.available()) 
{
 rSerial();
}
//  Serial.println(R);
if (R == -123 )
{
  t=1;
 
 // Serial.println(" ");
//  Serial.println("Loop aktif");

//R=0;
//ch="";
}
if (t==1)
{
  dSerial();
}
if (Status == 1)
{
 t=0;
  //R=0;
// ch="";
// Status =0;
}

  const unsigned long us = micros();
if (ledState1 == HIGH) 
  {
  if(us - prev_us <= halfCycle_us) 
  {
    return;
  }
  prev_us += halfCycle_us;
  countCycles ++;
  }
if (ledState1 == LOW)
{
  if(us - prev_us <= halfCycle_us_off) 
  {
    return;
  }
  prev_us += halfCycle_us_off;
  countCycles ++;
}

  // every five seconds
  /*   if(us - start_count_us >= 5000000)  {
  Serial.print("there have been ");
     Serial.println(countCycles);
     Serial.print("half-cycles in the past ");
     Serial.println(us - start_count_us);
     Serial.print(" microseconds.");

     start_count_us = us;
     countCycles = 0;
  }     */

 if(ledState1 != LOW)
 {
   ledState1 = LOW;  // Turn it off
 //  digitalWrite(ledPin1, ledState1);  // Update the actual LED
   PORTB = B00000000;
   //   PORTB = B00000000; // 13
 }
 else
 {
   ledState1 = HIGH;  // turn it on
   //digitalWrite(ledPin1, ledState1);      // Update the actual LED
      PORTB = B00000010;
      //   PORTB = B00100000;//13


 }

}
