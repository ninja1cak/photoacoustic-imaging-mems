/*
  Monitor input & output preamp mikrofon - STM32F103T6 (STM32duino)
  -------------------------------------------------------------------
  Board (Arduino IDE):
    Tools > Board              : STM32 MCU based boards > Generic STM32F1 series
    Tools > Board part number  : Generic F103T6Ux
    Tools > U(S)ART support    : Enabled (no generic 'Serial')
    Tools > USB support        : None

  Sambungan (nomor pin sesuai simbol STM32F103T6 di Proteus):
    PA0  (pin 7)  <- node INPUT  : pin 3 OPA350 (titik C3 / R3, ber-bias VREF)
    PA1  (pin 8)  <- node OUTPUT : titik R6 / C8 (yang juga ke osiloskop B)
    PA9  (pin 21) -> RXD Virtual Terminal (TX STM32)
    PA10 (pin 22) <- TXD Virtual Terminal (RX STM32, opsional)
    BOOT0 (pin 35) -> GND
    PB0  (pin 15) -> LOGICPROBE / LED (opsional, tanda program berjalan)

  Catatan:
  - ADC STM32 hanya membaca 0..3,3 V. Karena itu INPUT diambil di pin 3
    op-amp (sudah digeser ke VREF ~1,65 V), bukan langsung di generator
    (sinyal generator berayun di sekitar 0 V, jadi separuh negatifnya
    tidak terbaca).
  - analogRead() relatif lambat (orde 10-20 kS/s), jauh di bawah 2x
    frekuensi sinyal (5-80 kHz). Bentuk gelombang tidak bisa direkonstruksi,
    tetapi nilai min/max dari ribuan sampel acak tetap mendekati puncak
    sinyal, sehingga Vpp, DC (VREF), dan gain tetap bisa diukur.
    Untuk merekam bentuk gelombang dibutuhkan ADC + timer + DMA (tahap berikutnya).
*/

#include <Arduino.h>

// ---------------- Konfigurasi ----------------
const uint32_t PIN_IN   = PA0;     // input preamp (pin 3 OPA350)
const uint32_t PIN_OUT  = PA1;     // output preamp (setelah R6)
const float    V_ADC    = 3.3f;    // tegangan referensi ADC (VDDA)
const float    ADC_MAX  = 4095.0f; // ADC 12-bit
const uint32_t N_SAMPLE = 500;     // jumlah sampel per pengukuran (naikkan ke 2000 di hardware nyata)
const uint32_t BAUD     = 115200;

// 0 = ringkasan (Vmin, Vmax, Vpp, DC, gain)
// 1 = data mentah "in,out" per sampel (untuk Serial Plotter / cek cepat)
#define MODE_RAW 0

// USART1: RX = PA10, TX = PA9
// Core STM32 3.x: kelas serial konkret bernama "Uart"
// (HardwareSerial sekarang kelas abstrak dari ArduinoCore-API).
// Core 2.x ke bawah: masih bernama "HardwareSerial".
#if defined(STM32_CORE_VERSION_MAJOR) && (STM32_CORE_VERSION_MAJOR >= 3)
Uart SerialP(PA10, PA9);
#else
HardwareSerial SerialP(PA10, PA9);
#endif

// LED/heartbeat untuk debug di Proteus (pasang LOGICPROBE atau LED di PB0)
const uint32_t PIN_HEARTBEAT = PB0;

// ---------------- Clock untuk simulasi Proteus ----------------
// 1 = pakai osilator internal HSI 8 MHz tanpa PLL.
//     Paling aman di Proteus (tidak menunggu kristal/PLL) dan simulasi lebih ringan.
//     Set properti STM32 di Proteus: OSC Frequency = 8MHz, Clock Scale = Off.
// 0 = pakai konfigurasi clock bawaan core STM32duino (untuk hardware nyata).
#define USE_HSI_8MHZ 1

#if USE_HSI_8MHZ
extern "C" void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {};

  RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) { while (1) {} }

  RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                     RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_HSI;   // SYSCLK = 8 MHz
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK) { while (1) {} }

  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection    = RCC_ADCPCLK2_DIV2;    // ADC clock = 4 MHz
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK) { while (1) {} }
}
#endif

struct Stat {
  uint16_t mn;
  uint16_t mx;
  uint32_t sum;
};

static inline float toVolt(float code) {
  return code * V_ADC / ADC_MAX;
}

void setup() {
  pinMode(PIN_HEARTBEAT, OUTPUT);
  digitalWrite(PIN_HEARTBEAT, HIGH);   // tanda program sudah masuk setup()

  SerialP.begin(BAUD);
  SerialP.println();
  SerialP.println(F("=== Monitor preamp mikrofon - STM32F103T6 ==="));
  SerialP.println(F("PA0 = input (pin 3 op-amp), PA1 = output (setelah R6)"));

  analogReadResolution(12);

  // Tunggu kapasitor kopling & VREF stabil (C3*R3 = 100 ms, VREF = 50 ms).
  // Di Proteus simulasi berjalan lambat; 300 ms sudah cukup untuk C3/VREF ~ 3-6 tau.
  delay(300);
  SerialP.println(F("Mulai mengukur..."));
}

void loop() {
#if MODE_RAW
  uint16_t a = analogRead(PIN_IN);
  uint16_t b = analogRead(PIN_OUT);
  SerialP.print(toVolt(a), 4);
  SerialP.print(',');
  SerialP.println(toVolt(b), 4);
#else
  Stat sIn  = {4095, 0, 0};
  Stat sOut = {4095, 0, 0};

  uint32_t t0 = micros();
  for (uint32_t i = 0; i < N_SAMPLE; i++) {
    uint16_t a = analogRead(PIN_IN);
    uint16_t b = analogRead(PIN_OUT);

    if (a < sIn.mn) sIn.mn = a;
    if (a > sIn.mx) sIn.mx = a;
    sIn.sum += a;

    if (b < sOut.mn) sOut.mn = b;
    if (b > sOut.mx) sOut.mx = b;
    sOut.sum += b;
  }
  uint32_t dt = micros() - t0;

  float inMin  = toVolt(sIn.mn);
  float inMax  = toVolt(sIn.mx);
  float inDC   = toVolt((float)sIn.sum / N_SAMPLE);
  float inPP   = inMax - inMin;

  float outMin = toVolt(sOut.mn);
  float outMax = toVolt(sOut.mx);
  float outDC  = toVolt((float)sOut.sum / N_SAMPLE);
  float outPP  = outMax - outMin;

  float gain   = (inPP > 0.002f) ? (outPP / inPP) : 0.0f;  // hindari bagi ~0
  float rate   = (dt > 0) ? (2.0f * N_SAMPLE * 1000.0f / dt) : 0.0f; // kS/s total

  SerialP.print(F("IN : Vpp="));   SerialP.print(inPP * 1000.0f, 1);  SerialP.print(F(" mV"));
  SerialP.print(F("  min="));      SerialP.print(inMin, 3);
  SerialP.print(F("  max="));      SerialP.print(inMax, 3);
  SerialP.print(F("  DC="));       SerialP.print(inDC, 3);            SerialP.println(F(" V"));

  SerialP.print(F("OUT: Vpp="));   SerialP.print(outPP * 1000.0f, 1); SerialP.print(F(" mV"));
  SerialP.print(F("  min="));      SerialP.print(outMin, 3);
  SerialP.print(F("  max="));      SerialP.print(outMax, 3);
  SerialP.print(F("  DC="));       SerialP.print(outDC, 3);           SerialP.println(F(" V"));

  SerialP.print(F("Gain = "));     SerialP.print(gain, 1);
  if (gain > 0) {
    SerialP.print(F(" x  ("));     SerialP.print(20.0f * log10f(gain), 1); SerialP.print(F(" dB)"));
  }
  SerialP.print(F("   | laju ADC ~")); SerialP.print(rate, 1); SerialP.println(F(" kS/s"));

  // Peringatan clipping (output mendekati 0 V atau 3,3 V)
  if (outMin < 0.05f || outMax > (V_ADC - 0.05f)) {
    SerialP.println(F("!! Output mendekati batas 0/3,3 V -> kemungkinan clipping, kecilkan input"));
  }
  SerialP.println(F("-----------------------------------------------"));

  digitalWrite(PIN_HEARTBEAT, !digitalRead(PIN_HEARTBEAT));  // kedip tiap pengukuran
  delay(200);
#endif
}