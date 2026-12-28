/*
  mock_mic_fft_uno.ino
  Mock rekam audio 1 mikrofon + band pass filter + FFT, untuk Arduino UNO R3
  (ATmega328P, 16 MHz). Tanpa library dan tanpa rangkaian.
  Keluaran dibuat untuk LabVIEW: satu baris = satu grafik.

  Serial: 115200 baud, 8N1, akhir baris \n.

  PERINTAH
    RECORD;DURATION;FREQUENCY;FILTER_RANGE      contoh: RECORD;1;1000;200
      DURATION      lama satu rekaman, detik    (0.1-10)
      FREQUENCY     frekuensi tengah, Hz        (100-17000)
      FILTER_RANGE  lebar ke tiap sisi, Hz      (10-2000)
      Syarat RAM UNO: DURATION x FILTER_RANGE maksimum 200
      Rekaman diulang terus sampai STOP.
    STOP

  KELUARAN tiap rekaman (dipisah koma, desimal memakai titik)
    T,mic,n,x0,dx,y1,y2,...,yn    domain waktu:     x detik, y intensitas mV
    F,mic,n,x0,dx,y1,y2,...,yn    domain frekuensi: x Hz,    y intensitas mV
    P,mic,frekuensi,intensitas    puncak di dalam pita
    # ...                         pesan untuk manusia, abaikan di LabVIEW
  n = jumlah titik, x0 = nilai x titik pertama, dx = jarak antar titik.
  Kedua grafik sudah melewati band pass filter. Intensitas = amplitudo puncak.

  ISI SINYAL MOCK (sinyal utama selalu di FREQUENCY)
    A50      amplitudo sinyal utama, mV    (0-2000)
    G3000    frekuensi gangguan, Hz        (100-17000)
    B40      amplitudo gangguan, mV        (0-1000)
    N3       noise acak, mV rms            (0-200)
    H10      dengung listrik 50 Hz, mV     (0-500)
    ?        lihat setelan

  CARA KERJA: 1 detik = 10000 sampel = 20 KB, RAM UNO 2 KB. Jadi tiap sampel
  langsung difilter, digeser dari FREQUENCY ke 0 Hz, lalu diringkas (desimasi)
  menjadi <= 625 titik kompleks. Besarnya tiap titik = intensitas domain waktu,
  dan FFT dari titik-titik itu = FFT seluruh rekaman di dalam pita filter.
*/

#if !defined(__AVR_ATmega328P__)
#error "Sketch ini khusus Arduino UNO R3 (ATmega328P)."
#endif

// ---------- Setelan tetap ----------
const float    MV_PER_LSB = 5000.0 / 1024;          // ADC 10-bit, referensi 5 V
const int16_t  BIAS_MV    = 1650;                   // titik tengah keluaran preamp
const int16_t  ADC_MAKS   = 675;                    // preamp terpotong di 3.3 V
const uint16_t MAKS_IQ    = 625;                    // titik kompleks di RAM
const float    MAKS_LUAS  = 200;                    // DURATION x FILTER_RANGE

// RAM hampir penuh: fungsi besar tidak boleh digabung compiler (hemat stack)
#define TERPISAH __attribute__((noinline))

// ---------- Setelan yang bisa diubah lewat Serial ----------
float durasiS   = 1;
float frekHz    = 1000;
float rentangHz = 200;
float ampMv     = 50;
float gangguHz  = 3000;
float gangguMv  = 40;
float noiseMv   = 3;
float humMv     = 10;

bool    mulaiRekam = false;   // diisi oleh perintah RECORD
const uint8_t NOMOR_MIC = 1;
float   fs;                   // laju sampel, dipilih otomatis di pilihLaju()
uint8_t langkahUs;            // jarak antar sampel, mikrodetik

// Isi pita filter: bagian real dan imajiner, 8-bit dengan skala bersama
int8_t   iq[MAKS_IQ][2];
uint16_t jumlahIq;
float    skalaIq;             // mV per satuan iq

// =====================================================================
//  1. SINUS DAN SINYAL MOCK
// =====================================================================

// Seperempat gelombang sinus, 0-90 derajat, skala 16384
const int16_t SINUS[257] PROGMEM = {
  0, 101, 201, 302, 402, 503, 603, 704, 804, 904, 1005, 1105, 1205, 1306,
  1406, 1506, 1606, 1706, 1806, 1906, 2006, 2105, 2205, 2305, 2404, 2503,
  2603, 2702, 2801, 2900, 2999, 3098, 3196, 3295, 3393, 3492, 3590, 3688,
  3786, 3883, 3981, 4078, 4176, 4273, 4370, 4467, 4563, 4660, 4756, 4852,
  4948, 5044, 5139, 5235, 5330, 5425, 5520, 5614, 5708, 5803, 5897, 5990,
  6084, 6177, 6270, 6363, 6455, 6547, 6639, 6731, 6823, 6914, 7005, 7096,
  7186, 7276, 7366, 7456, 7545, 7635, 7723, 7812, 7900, 7988, 8076, 8163,
  8250, 8337, 8423, 8509, 8595, 8680, 8765, 8850, 8935, 9019, 9102, 9186,
  9269, 9352, 9434, 9516, 9598, 9679, 9760, 9841, 9921, 10001, 10080, 10159,
  10238, 10316, 10394, 10471, 10549, 10625, 10702, 10778, 10853, 10928,
  11003, 11077, 11151, 11224, 11297, 11370, 11442, 11514, 11585, 11656,
  11727, 11797, 11866, 11935, 12004, 12072, 12140, 12207, 12274, 12340,
  12406, 12472, 12537, 12601, 12665, 12729, 12792, 12854, 12916, 12978,
  13039, 13100, 13160, 13219, 13279, 13337, 13395, 13453, 13510, 13567,
  13623, 13678, 13733, 13788, 13842, 13896, 13949, 14001, 14053, 14104,
  14155, 14206, 14256, 14305, 14354, 14402, 14449, 14497, 14543, 14589,
  14635, 14680, 14724, 14768, 14811, 14854, 14896, 14937, 14978, 15019,
  15059, 15098, 15137, 15175, 15213, 15250, 15286, 15322, 15357, 15392,
  15426, 15460, 15493, 15525, 15557, 15588, 15619, 15649, 15679, 15707,
  15736, 15763, 15791, 15817, 15843, 15868, 15893, 15917, 15941, 15964,
  15986, 16008, 16029, 16049, 16069, 16088, 16107, 16125, 16143, 16160,
  16176, 16192, 16207, 16221, 16235, 16248, 16261, 16273, 16284, 16295,
  16305, 16315, 16324, 16332, 16340, 16347, 16353, 16359, 16364, 16369,
  16373, 16376, 16379, 16381, 16383, 16384, 16384
};

// fase: 65536 = satu putaran
static inline __attribute__((always_inline)) int16_t sinus(uint16_t fase) {
  uint16_t i = fase >> 6;
  uint16_t j = i & 255;
  if (i & 256) j = 256 - j;
  int16_t s = pgm_read_word(&SINUS[j]);
  return (i & 512) ? -s : s;
}
static inline __attribute__((always_inline)) int16_t kosinus(uint16_t fase) { return sinus(fase + 16384); }

uint32_t langkahFase(float hz) { return hz / fs * 4294967296.0; }

uint16_t acak = 0xACE1;
static inline uint16_t bilanganAcak() {             // xorshift 16-bit
  acak ^= acak << 7;
  acak ^= acak >> 9;
  acak ^= acak << 8;
  return acak;
}

struct Osilator {
  uint32_t fase, langkah;
  int16_t  gain;
  void mulai(float hz, float mv) {
    fase = (uint32_t)bilanganAcak() << 16;                // awal rekaman tidak sinkron
    langkah = langkahFase(hz);
    gain = mv / MV_PER_LSB * 16 * 4;                // satuan 1/16 LSB
  }
  int16_t berikut() {
    fase += langkah;
    return ((int32_t)sinus(fase >> 16) * gain) >> 16;
  }
} utama, ganggu, hum;

int16_t  gainNoise;
TERPISAH void mulaiMock() {
  utama.mulai(frekHz, ampMv);
  ganggu.mulai(gangguHz, gangguMv);
  hum.mulai(50, humMv);
  gainNoise = noiseMv / MV_PER_LSB * 16 * 256 / 147.8;  // 147.8 = simpangan baku r
}

// Pengganti pembacaan ADC: 0-675, bias 1.65 V
int16_t bacaMicMock() {
  uint16_t a = bilanganAcak(), b = bilanganAcak();
  int16_t r = (int16_t)((a & 255) + (a >> 8) + (b & 255) + (b >> 8)) - 510;
  int16_t v = BIAS_MV / MV_PER_LSB * 16;
  v += utama.berikut() + ganggu.berikut() + hum.berikut();
  v += ((int32_t)r * gainNoise) >> 8;
  v >>= 4;
  return constrain(v, 0, ADC_MAKS);
}

// =====================================================================
//  2. BAND PASS FILTER: Butterworth orde 4 (2 biquad)
//     Batas -3 dB di FREQUENCY - FILTER_RANGE dan FREQUENCY + FILTER_RANGE
// =====================================================================

struct Biquad {
  float b0, a1, a2;                   // b1 = 0, b2 = -b0
  float z1, z2;
  float proses(float x) {
    float y = b0 * x + z1;
    z1 = z2 - a1 * y;
    z2 = -b0 * x - a2 * y;
    return y;
  }
} bpf[2];

TERPISAH void hitungFilter() {
  // Batas pita, disesuaikan untuk transformasi bilinear
  float w1 = tan(PI * (frekHz - rentangHz) / fs);
  float w2 = tan(PI * (frekHz + rentangHz) / fs);
  float bw = w2 - w1, w0kuadrat = w1 * w2;

  // Kutub Butterworth orde 2 (-1 + j)/akar(2) dijadikan kutub band pass:
  //   s = p +- akar(p^2 - w0^2),  p = bw/2 * (-1 + j)/akar(2)
  float pr = -bw / 2 * M_SQRT1_2, pi = -pr;
  float qr = pr * pr - pi * pi - w0kuadrat, qi = 2 * pr * pi;
  float m  = sqrt(qr * qr + qi * qi);
  float ar = sqrt(max(0.0f, (m + qr) / 2));
  float ai = -sqrt(max(0.0f, (m - qr) / 2));        // qi selalu negatif

  for (uint8_t i = 0; i < 2; i++) {
    float sr = i ? pr - ar : pr + ar;
    float si = i ? pi - ai : pi + ai;
    float c1 = -2 * sr, c0 = sr * sr + si * si;     // s^2 + c1 s + c0
    float a0 = 1 + c1 + c0;
    bpf[i].b0 = bw / a0;
    bpf[i].a1 = 2 * (c0 - 1) / a0;
    bpf[i].a2 = (1 - c1 + c0) / a0;
  }
}

// =====================================================================
//  3. DESIMASI: filter CIC orde 4, menyisakan 1 dari tiap D sampel
// =====================================================================

struct Cic {
  int64_t jumlah[4], lalu[4];
  void kosongkan() { memset(this, 0, sizeof(*this)); }
  void masuk(int32_t x) {
    jumlah[0] += x;
    for (uint8_t i = 1; i < 4; i++) jumlah[i] += jumlah[i - 1];
  }
  float keluar() {
    int64_t x = jumlah[3];
    for (uint8_t i = 0; i < 4; i++) { int64_t t = x - lalu[i]; lalu[i] = x; x = t; }
    return x;
  }
} cicI, cicQ;

// Penguatan CIC pada jarak df dari FREQUENCY (dikoreksi saat mencetak)
TERPISAH float gainCic(float df, uint16_t D) {
  float x = PI * df / fs;
  if (fabs(x) < 1e-6) return 1;
  float g = sin(x * D) / (D * sin(x));
  return sq(g) * sq(g);
}

// Simpan satu titik; bila tidak muat 8-bit, semua titik lama dibagi dua
TERPISAH void simpanIq(uint16_t n, float re, float im) {
  while (max(fabs(re), fabs(im)) > 127 * skalaIq) {
    skalaIq *= 2;
    for (uint16_t i = 0; i < n; i++) { iq[i][0] /= 2; iq[i][1] /= 2; }
  }
  iq[n][0] = lround(re / skalaIq);
  iq[n][1] = lround(im / skalaIq);
}

// =====================================================================
//  4. PERINTAH STOP
// =====================================================================

// Baca satu baris dari Serial Monitor; hasilnya panjang teks (0 = kosong)
uint8_t bacaBaris(char *s, uint8_t ukuran) {
  if (!Serial.available()) return 0;
  uint8_t n = Serial.readBytesUntil('\n', s, ukuran - 1);
  while (n && isspace(s[n - 1])) n--;               // buang \r dan spasi di akhir
  s[n] = 0;
  return n;
}

bool perintahStop(const char *s) { return strcasecmp_P(s, PSTR("STOP")) == 0; }

TERPISAH bool dimintaStop() {
  if (!Serial.available()) return false;
  char s[8];
  return bacaBaris(s, sizeof(s)) && perintahStop(s);
}

// =====================================================================
//  5. REKAM + BARIS DOMAIN WAKTU (T)
// =====================================================================

// Awal baris grafik: jenis,mic,n,x0,dx
TERPISAH void cetakAwalBaris(char jenis, uint16_t n, float x0, float dx) {
  Serial.print(jenis);
  Serial.print(',');  Serial.print(NOMOR_MIC);
  Serial.print(',');  Serial.print(n);
  Serial.print(',');  Serial.print(x0, 2);
  Serial.print(',');  Serial.print(dx, 6);
}

// Koma lalu angka positif dengan 2 desimal (lebih hemat stack dari Serial.print)
TERPISAH void cetakNilai(float nilai) {
  uint32_t v = lround(nilai * 100);
  char teks[12];
  uint8_t i = sizeof(teks);
  teks[--i] = 0;
  for (uint8_t digit = 0; digit < 3 || v; digit++) {
    if (digit == 2) teks[--i] = '.';
    teks[--i] = '0' + v % 10;
    v /= 10;
  }
  teks[--i] = ',';
  while (teks[i]) Serial.write(teks[i++]);
}

// Intensitas satu titik waktu = 2 x besar vektor (re, im). Titik tetangga
// dipakai untuk mengoreksi pelemahan CIC di dekat tepi pita.
float intensitas(const float *lalu, const float *kini, const float *depan) {
  float re = 1.4 * kini[0] - 0.2 * (lalu[0] + depan[0]);
  float im = 1.4 * kini[1] - 0.2 * (lalu[1] + depan[1]);
  return 2 * sqrt(re * re + im * im);
}

// Rekam jumlahTitik x D sampel, cetak isi baris T, simpan isi pita ke iq[]. false = STOP
TERPISAH bool rekam(uint16_t jumlahTitik, uint16_t D) {
  for (uint8_t i = 0; i < 2; i++) bpf[i].z1 = bpf[i].z2 = 0;
  cicI.kosongkan();
  cicQ.kosongkan();
  mulaiMock();
  jumlahIq = 0;
  skalaIq = 0.01;
  uint32_t fase = 0, langkah = langkahFase(frekHz);
  // 10 (satuan 0.1 mV) x 16384 / 256 (skala sinus), dan penguatan CIC = D^4
  const float skalaCic = 1.0 / (10.0 * 64) / sq((float)D) / sq((float)D);
  float z[3][2] = {{0, 0}, {0, 0}, {0, 0}};         // titik lalu, kini, depan

  while (jumlahIq < jumlahTitik) {
    for (uint16_t i = 0; i < D; i++) {
      int16_t adc = bacaMicMock();
      int16_t mic = (((int32_t)adc * 3125) >> 6) - BIAS_MV * 10;  // satuan 0.1 mV
      int16_t y = lround(bpf[1].proses(bpf[0].proses(mic)));

      // Geser FREQUENCY ke 0 Hz, lalu jumlahkan untuk desimasi
      cicI.masuk(((int32_t)y *  kosinus(fase >> 16)) >> 8);
      cicQ.masuk(((int32_t)y * -sinus(fase >> 16)) >> 8);
      fase += langkah;
    }
    memmove(z[0], z[1], 4 * sizeof(float));
    z[2][0] = cicI.keluar() * skalaCic;
    z[2][1] = cicQ.keluar() * skalaCic;
    simpanIq(jumlahIq, z[2][0], z[2][1]);
    jumlahIq++;
    if (jumlahIq > 1) cetakNilai(intensitas(z[0], z[1], z[2]));
    if (dimintaStop()) { Serial.println(); return false; }
  }
  cetakNilai(intensitas(z[1], z[2], z[2]));         // titik terakhir
  Serial.println();
  return true;
}

// =====================================================================
//  6. FFT DI DALAM PITA + BARIS DOMAIN FREKUENSI (F)
// =====================================================================

// jumlah += c * x, ditulis dalam assembly karena dijalankan sejuta kali per rekaman
static inline __attribute__((always_inline)) void tambahKali(int32_t &jumlah, int16_t c, int8_t x) {
  uint8_t tanda;
  asm volatile(
    "clr   %[t]            \n\t"
    "mulsu %[x], %A[c]     \n\t"    // x * byte bawah c
    "sbc   %[t], %[t]      \n\t"
    "add   %A[j], r0       \n\t"
    "adc   %B[j], r1       \n\t"
    "adc   %C[j], %[t]     \n\t"
    "adc   %D[j], %[t]     \n\t"
    "clr   %[t]            \n\t"
    "muls  %[x], %B[c]     \n\t"    // x * byte atas c
    "sbc   %[t], %[t]      \n\t"
    "add   %B[j], r0       \n\t"
    "adc   %C[j], r1       \n\t"
    "adc   %D[j], %[t]     \n\t"
    "clr   r1              \n\t"
    : [j] "+r" (jumlah), [t] "=&r" (tanda)
    : [c] "a" (c), [x] "a" (x)
    : "r0");
}

// Satu titik spektrum: k = 0 di FREQUENCY, k = 1 satu langkah di atasnya
TERPISAH void hitungTitik(int16_t k, float *re, float *im) {
  uint32_t fase = 0, langkah = (uint32_t)(4294967296.0 / jumlahIq) * (int32_t)k;
  int32_t a = 0, b = 0;
  const int8_t *p = iq[0], *akhir = p + 2 * jumlahIq;
  while (p < akhir) {
    int16_t c = kosinus(fase >> 16), s = sinus(fase >> 16);
    int8_t  i = *p++, q = *p++;
    fase += langkah;
    tambahKali(a, c, i);                            // real     = c i + s q
    tambahKali(a, s, q);
    s = -s;
    tambahKali(b, c, q);                            // imajiner = c q - s i
    tambahKali(b, s, i);
  }
  *re = a / 16384.0;
  *im = b / 16384.0;
}

TERPISAH bool cetakFrekuensi(uint16_t D, float langkahHz, int16_t K) {
  float re[3], im[3];                               // titik k-1, k, k+1
  hitungTitik(-K - 1, &re[0], &im[0]);
  hitungTitik(-K,     &re[1], &im[1]);
  float sebelum = 0, kini = 0, puncak = -1, dayaPuncak = 0, frekPuncak = 0;
  bool tambahKanan = false;

  for (int16_t k = -K; k <= K; k++) {
    if (dimintaStop()) { Serial.println(); return false; }
    hitungTitik(k + 1, &re[2], &im[2]);
    // Jendela Hann, dikerjakan langsung di domain frekuensi
    float x = 2 * re[1] - re[0] - re[2];
    float y = 2 * im[1] - im[0] - im[2];
    sebelum = kini;
    kini = sqrt(x * x + y * y) / jumlahIq * skalaIq / gainCic(k * langkahHz, D);

    cetakNilai(kini);

    if (tambahKanan) dayaPuncak += sq(kini);        // tetangga kanan puncak
    tambahKanan = false;
    if (kini > puncak) {
      puncak = kini;
      frekPuncak = frekHz + k * langkahHz;
      dayaPuncak = sq(sebelum) + sq(kini);
      tambahKanan = true;
    }
    re[0] = re[1]; im[0] = im[1];
    re[1] = re[2]; im[1] = im[2];
  }
  // Amplitudo dari daya 3 titik (tahan terhadap frekuensi di antara dua titik)
  Serial.println();
  Serial.print(F("P,"));
  Serial.write('0' + NOMOR_MIC);
  cetakNilai(frekPuncak);
  cetakNilai(sqrt(dayaPuncak * 2 / 3));
  Serial.println();
  return true;
}

// Laju sampel terkecil yang masih cukup untuk pita filter dan gangguan mock.
// Ketiganya bisa dicapai ADC UNO (minimum 416 siklus per sampel).
TERPISAH void pilihLaju() {
  float tertinggi = max(frekHz + rentangHz, gangguMv > 0 ? gangguHz : 0.0f);
  if      (tertinggi <= 4500) langkahUs = 100;      // 10000 Hz
  else if (tertinggi <= 9000) langkahUs = 50;       // 20000 Hz
  else                        langkahUs = 26;       // 38461.54 Hz
  fs = 1e6 / langkahUs;
}

TERPISAH void cetakJudul(uint16_t ke, uint32_t jumlahSampel) {
  Serial.print(F("# REKAMAN "));   Serial.print(ke);
  Serial.print(F(": "));             Serial.print(durasiS, 1);
  Serial.print(F(" s, "));           Serial.print(jumlahSampel);
  Serial.print(F(" sampel, fs "));   Serial.print(fs, 1);
  Serial.print(F(" Hz, pita "));     Serial.print(frekHz - rentangHz, 0);
  Serial.print('-');                 Serial.print(frekHz + rentangHz, 0);
  Serial.println(F(" Hz"));
}

TERPISAH void rekamSampaiStop() {
  pilihLaju();
  hitungFilter();
  uint32_t jumlahSampel = lround(fs * durasiS);
  uint16_t D = (jumlahSampel + MAKS_IQ - 1) / MAKS_IQ;
  // Titik jangan lebih rapat dari yang perlu, supaya sisa gelombang di
  // 2 x FREQUENCY tidak ikut muncul di grafik intensitas
  D = max(D, (uint16_t)(fs / max(3.125f * rentangHz, frekHz)));
  uint16_t jumlahTitik = jumlahSampel / D;
  float langkahHz = fs / D / jumlahTitik;           // = 1 / lama rekaman
  int16_t K = rentangHz / langkahHz + 0.01;         // titik di tiap sisi FREQUENCY

  for (uint16_t ke = 1; ; ke++) {
    cetakJudul(ke, jumlahSampel);
    cetakAwalBaris('T', jumlahTitik, 0, D / fs);
    if (!rekam(jumlahTitik, D)) break;
    cetakAwalBaris('F', 2 * K + 1, frekHz - K * langkahHz, langkahHz);
    if (!cetakFrekuensi(D, langkahHz, K) || dimintaStop()) break;
  }
  Serial.println(F("# STOP"));
}

// =====================================================================
//  7. PERINTAH SERIAL
// =====================================================================

TERPISAH void cetakSetelan() {
  Serial.print(F("# RECORD;"));  Serial.print(durasiS, 1);
  Serial.print(';');           Serial.print(frekHz, 0);
  Serial.print(';');           Serial.print(rentangHz, 0);
  Serial.print(F("  A"));      Serial.print(ampMv, 1);
  Serial.print(F("  G"));      Serial.print(gangguHz, 0);
  Serial.print(F("  B"));      Serial.print(gangguMv, 1);
  Serial.print(F("  N"));      Serial.print(noiseMv, 1);
  Serial.print(F("  H"));      Serial.println(humMv, 1);
}

// Ubah teks menjadi angka; false bila bukan angka atau di luar rentang
TERPISAH bool bacaAngka(const char *teks, const __FlashStringHelper *nama, float mn, float mx, float *hasil) {
  char *sisa = NULL;
  float x = teks ? strtod(teks, &sisa) : 0;
  if (teks && sisa != teks && *sisa == 0 && x >= mn && x <= mx) {
    *hasil = x;
    return true;
  }
  Serial.print(F("# ERROR: "));    Serial.print(nama);
  Serial.print(F(" harus "));    Serial.print(mn, mn < 1 && mn > 0 ? 1 : 0);
  Serial.print(F(" sampai "));   Serial.println(mx, 0);
  return false;
}

// RECORD;DURATION;FREQUENCY;FILTER_RANGE
TERPISAH void perintahRecord(char *s) {
  char *kolom[4];
  uint8_t n = 0;
  for (char *p = s; p && n < 4; n++) {              // pisahkan di tanda ';'
    kolom[n] = p;
    p = strchr(p, ';');
    if (p) *p++ = 0;
    if (n == 3 && p) n = 4;                         // kolom berlebih
  }
  if (n != 4 || strcasecmp_P(kolom[0], PSTR("RECORD")) != 0) {
    Serial.println(F("# ERROR: format RECORD;DURATION;FREQUENCY;FILTER_RANGE, contoh RECORD;1;1000;200"));
    return;
  }
  float t, f, r;
  if (!bacaAngka(kolom[1], F("DURATION (detik)"), 0.1, 10, &t)) return;
  if (!bacaAngka(kolom[2], F("FREQUENCY (Hz)"), 100, 17000, &f)) return;
  if (!bacaAngka(kolom[3], F("FILTER_RANGE (Hz)"), 10, 2000, &r)) return;
  if (f - r < 50 || f + r > 17000) {
    Serial.println(F("# ERROR: batas pita (FREQUENCY +- FILTER_RANGE) harus di antara 50 dan 17000 Hz"));
    return;
  }
  if (t * r > MAKS_LUAS + 0.01) {
    Serial.print(F("# ERROR: RAM UNO tidak cukup. Untuk DURATION "));
    Serial.print(t, 1);
    Serial.print(F(" s, FILTER_RANGE maksimum "));
    Serial.print(MAKS_LUAS / t, 0);
    Serial.println(F(" Hz"));
    return;
  }
  durasiS = t;
  frekHz = f;
  rentangHz = r;
  mulaiRekam = true;                // dijalankan dari loop()
}

TERPISAH void setel(float *tujuan, const char *teks, float mn, float mx) {
  if (bacaAngka(teks, F("Nilai"), mn, mx, tujuan)) cetakSetelan();
}

TERPISAH void bacaPerintah() {
  char s[48];
  uint8_t n = bacaBaris(s, sizeof(s));
  if (n == 0) return;
  for (uint8_t i = 0; i < n; i++) if (s[i] == ',') s[i] = '.';   // 0,5 = 0.5

  if (strchr(s, ';') || n > 7) { perintahRecord(s); return; }
  if (perintahStop(s)) { Serial.println(F("# Tidak sedang merekam.")); return; }

  switch (toupper(s[0])) {
    case 'A': setel(&ampMv,    s + 1, 0, 2000);    break;
    case 'G': setel(&gangguHz, s + 1, 100, 17000); break;
    case 'B': setel(&gangguMv, s + 1, 0, 1000);    break;
    case 'N': setel(&noiseMv,  s + 1, 0, 200);     break;
    case 'H': setel(&humMv,    s + 1, 0, 500);     break;
    case '?': cetakSetelan(); break;
    default:
      Serial.println(F("# Perintah: RECORD;DURATION;FREQUENCY;FILTER_RANGE | STOP | A G B N H ?"));
  }
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);              // tetap jalan walau "No Line Ending"
  Serial.println(F("# Mock 1 mic + band pass + FFT, Arduino UNO"));
  Serial.println(F("# Ketik: RECORD;DURATION;FREQUENCY;FILTER_RANGE   contoh: RECORD;1;1000;200"));
  Serial.println(F("# Rekaman diulang terus sampai kamu ketik STOP."));
  cetakSetelan();
  Serial.println(F("# SIAP"));
}

void loop() {
  bacaPerintah();
  if (mulaiRekam) {
    mulaiRekam = false;
    rekamSampaiStop();
  }
}