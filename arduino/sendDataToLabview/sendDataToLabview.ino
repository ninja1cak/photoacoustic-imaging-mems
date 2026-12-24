String data[4];
String received, mode="IDLE";
String rawMicInput, micInput[3];

int frequency, filterRange, duration;

void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);
  randomSeed(analogRead(A0));
}

void loop() {
  // put your main code here, to run repeatedly:
  readSerial();
  if(mode.startsWith("RECORD")) {
    rawMicInput = mode.substring(7);
    split(rawMicInput, ';', micInput, 3);
    
    duration = micInput[0].toInt();
    frequency = micInput[1].toInt();
    filterRange = micInput[2].toInt();
    
    for (int i = 0; i < 4; i++) {
      float v = abs(random(-1000000, -499999) / 10000.0);   // -100.0000 .. -50.0000
      data[i] = String(v, 4);                          // float → String, 4 desimal
    }
    kirimHasil(data);
    delay(duration);
    mode="STOP";
  }
}

void kirimHasil(String I[4]) {
  Serial.print("s");
  for (int i = 0; i < 4; i++) { Serial.print(','); Serial.print(I[i]); }
  Serial.print(','); Serial.print("d");
  Serial.print('\n');          // terminator, wajib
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