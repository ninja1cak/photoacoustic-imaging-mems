String received, rawInput;
String mode = "IDLE";
String xyInput[5];

int xPoint = 0, yPoint = 0, distance = 0;
int startIndex = 0;

void setup() {
  // put your setup code here, to run once:
  Serial.begin(9600);
}

void loop() {
  // put your main code here, to run repeatedly:
  readSerial();
  delay(1000);
  Serial.println(mode.indexOf(";"));

  if(mode.startsWith("INPUT")) {
    rawInput = mode.substring(6);
    split(rawInput, ';', xyInput, 3);
    xPoint = xyInput[0].toInt();
    yPoint = xyInput[1].toInt();
    distance = xyInput[2].toInt();
    Serial.println(xPoint);
    Serial.println(yPoint);
    Serial.println(distance);
  }

  if(mode == "IDLE"){
    return;
  }

  if(mode == "RIGHT"){
    moveRight();
  }

  if(mode == "LEFT"){
    moveLeft();
  }

  if(mode == "DOWN"){
    moveDown();
  }
}

void readSerial(){
  while (Serial.available()) {
    delay(10);
    if (Serial.available() > 0) {
    char c = Serial.read();
    received +=c;
    }  
  }

  if (received.length()>0){
    mode = received;
    mode.trim();
  }

  received = "";
}

void moveRight() {
  Serial.println("MOVE_RIGHT");
}

void moveLeft() {
  Serial.println("MOVE_LEFTT");
}

void moveDown() {
  Serial.println("MOVE_DOWN");
}

void initialPosition() {
  Serial.println("INITIAL_POSITION");
}

// Splits `data` by `sep` into `out`. Returns the number of parts.
// Stops at `maxParts` so it never writes past the array.
int split(const String &data, char separator, String out[], int maxParts) {
  int count = 0;
  int start = 0;

  for (int i = 0; i <= data.length() && count < maxParts; i++) {
    if (i == data.length() || data.charAt(i) == separator) {
      out[count++] = data.substring(start, i);
      start = i + 1;
    }
  }

  return count;
}