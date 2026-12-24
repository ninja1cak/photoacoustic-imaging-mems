//Arduino Sketch

// defines pins numbers
const int stepPin = 2; //
const int dirPin  = 5; //
const int enPin  = 8; //

const int stepPin2 = 3; //3
const int dirPin2  = 6; //6
const int enPin2  = 8; //

//bagian pin switch
#define SW1 7
#define SW2 10
const int SW3  = 4;
const int SW4 = 3;

const int laser_Pin =12;



// Switch
int S1;
int S2;
bool S3;
bool S4;

//serial variable
int t =0;
int g =0;
int b=0;
int rev1 =0;
int rev2 =0;

int currentAngle = 0;
int angle = 0;
float stepPerAngle = 1.8; // full step = 1.8
int   numstep;

int currentAngle2 = 0;
int angle2 = 0;
float stepPerAngle2 = 1.8; // full step = 1.8
int   numstep2;
  int delayS = 300;



String ch;
String Stepper1;
String Stepper2;

String received;

void rSerial(){
while (Serial.available()) {
   delay(10);
   if (Serial.available() > 0) {
   char c = Serial.read();
   received +=c;
   }  
  }
if (received.length()>0){
ch = received;
   } 
  received = "";
  //Serial.println(ch);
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
Stepper1 = array[0];
Stepper2 = array[1];
/*

Serial.print("Stepper 1 = ");
Serial.println(Stepper1);
Serial.print("Stepper 2 = ");
Serial.println(Stepper2);
*/

}
void R_SW()
{
  S1=digitalRead(SW1);
  S2=digitalRead(SW2);
  S3=digitalRead(SW3);
  S4=digitalRead(SW4);

  
  //Serial.println("1111");
  Serial.println(S1);
  Serial.println(S2);
//  Serial.print("Switch2 = ");
//  Serial.println(S2);
}
void Home()
{
  digitalWrite(dirPin,HIGH);
  digitalWrite(dirPin2,LOW);
  float balik = 190000;
  float baliky = 190000;
  rev1=0;
  rev2=0;
  for(int x = 0; x < balik; x++) 
    {
       R_SW();
       if (S1 == 1)
       {
        Serial.println("jalan");
         rev1=1;
         break;

       }
         delayMicroseconds(3);
         digitalWrite(stepPin,HIGH);
         delayMicroseconds(300);
         digitalWrite(stepPin,LOW);
         delayMicroseconds(300);
       }
       

  R_SW();
  if (rev1 == 1)
      {
        digitalWrite(dirPin,LOW);
        rev1=0;
        balik = 10000; //alat 1 16000 alat2 14000
        for(int x = 0; x < balik; x++) 
          {
            delayMicroseconds(300);
            digitalWrite(stepPin,HIGH);
            delayMicroseconds(300);
            digitalWrite(stepPin,LOW);
            delayMicroseconds(300);   
          }
       }
       
  for(int x = 0; x < baliky; x++) 
    {
       R_SW();
       if (S2 == 1)
       {
        Serial.println("Mlaku");
         rev2=1;
         break;

       }
         delayMicroseconds(300);
         digitalWrite(stepPin2,HIGH);
         delayMicroseconds(300);
         digitalWrite(stepPin2,LOW);
         delayMicroseconds(300);
       }     
  R_SW();
  if (rev2 == 1)
      {
        digitalWrite(dirPin2,HIGH);
        rev2=0;
        baliky = 4000; // alat 1 18500 alat 2 17000
        for(int x = 0; x <
        baliky; x++) 
          {
            delayMicroseconds(300);
            digitalWrite(stepPin2,HIGH);
            delayMicroseconds(300);
            digitalWrite(stepPin2,LOW);
            delayMicroseconds(300);   
          }
       }
                ch= "NULL";

}

void setup() {
  Serial.begin(115200);
  // Sets the two pins as Outputs
  pinMode(stepPin,OUTPUT);
  pinMode(dirPin,OUTPUT);

  pinMode(enPin,OUTPUT);
  digitalWrite(enPin,LOW);
  digitalWrite(dirPin,HIGH);

  //pin switch
  pinMode(SW1,INPUT);
  pinMode(SW2,INPUT);
  pinMode(SW3,INPUT);
  pinMode(SW4, INPUT);
  pinMode(laser_Pin,OUTPUT);
  digitalWrite(laser_Pin,LOW);

  // BAGIAN 2
    pinMode(stepPin2,OUTPUT);
  pinMode(dirPin2,OUTPUT);

  pinMode(enPin2,OUTPUT);
  digitalWrite(enPin2,LOW);
  digitalWrite(dirPin2,HIGH);
 // Home();
 
}

void loop() {
 // delay(700);
   //     Serial.println("100");

//   delay(300);


 
 rSerial();
dSerial();
R_SW();

if (ch=="ON")
{
  digitalWrite(laser_Pin,HIGH);
}
if (ch=="OFF")
{
  digitalWrite(laser_Pin,LOW);
}
if (ch=="Home")
{
  Home();
}
// Serial.println(ch);
 float a = Stepper1.toFloat()*1000;
 float b = Stepper2.toFloat()*1000; //
 //Serial.println(a);
 //Serial.println(b);
    int n;
    angle = a*(1); //39610/360 normaly 30
//    Serial.print("sudut = ");
//    Serial.println(angle);

    if( currentAngle != angle ){
        //Serial.println(g);
        delay(50);

        if( currentAngle < angle){
            digitalWrite(dirPin,HIGH);
             n = angle - currentAngle;
            numstep = ( n / stepPerAngle);
           
        }
        else if( currentAngle > angle){
            digitalWrite(dirPin,LOW);
            n = currentAngle - angle;
            if( angle == 0){
               n =currentAngle;
            }
            numstep = n / stepPerAngle;
        }

        for(int x = 0; x < numstep; x++) {
           delayMicroseconds(delayS);
           digitalWrite(stepPin,HIGH);
           delayMicroseconds(delayS);
           digitalWrite(stepPin,LOW);
           delayMicroseconds(delayS);
         /*
           R_SW();
           if (S3 == 0)
           {
            break;
           }
           if (S1==1)
           {
            break;
           }
           */
        }


        currentAngle = angle;
   
        //Serial.println(angle);
        //Serial.println(n);
        //Serial.println(numstep);
    }
// bagian 2
    int n2;
    angle2 = b*(1); //normaly 30

    if( currentAngle2 != angle2 ){

        if( currentAngle2 < angle2){
            digitalWrite(dirPin2,HIGH);
             n2 = angle2 - currentAngle2;
            numstep2 = ( n2 / stepPerAngle2);
           
        }
        else if( currentAngle2 > angle2){
            digitalWrite(dirPin2,LOW);
            n2 = currentAngle2 - angle2;
            if( angle2 == 0){
               n2 =currentAngle2;
            }
            numstep2 = n2 / stepPerAngle2;
        }

        for(int x = 0; x < numstep2; x++) {
           delayMicroseconds(delayS);
           digitalWrite(stepPin2,HIGH);
           delayMicroseconds(delayS);
           digitalWrite(stepPin2,LOW);
           delayMicroseconds(delayS);
           /*
           R_SW();
           if (S4 == 0)
           {
            break;
           }
           if (S2==1)
           {
            break;
           }
           */
        }
        if (a != 0 && b !=0)
        {
          g=900;
        //  Serial.println(g);
 
        }
        if (a== 0 && b ==0)
        {
          g=1;
        }

          currentAngle2 = angle2;
          g=1;
        //  Serial.println(g); 
        //Serial.println(g);
      //  Serial.println(angle2);
        //Serial.println(n2);
        //Serial.println(numstep2);
        
    }
    //bagian home

    if (ch == "zero")
    {
      a=0;
      b=0;
    }
//delay(200);
//Serial.println(g);
delay(10);

   
  
}
