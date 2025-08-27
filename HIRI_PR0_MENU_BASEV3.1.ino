#include <Wire.h>
#include <U8g2lib.h>
#include "RTClib.h"
#include <Adafruit_NeoPixel.h>
#include <SoftwareSerial.h>
#include <OneButton.h>
//------animacon--------
// Variables para la animación
int logoXOffset = -25;  // Logo entra desde la izquierda
int hiriXOffset = 128;  // "HIRI" entra desde la derecha
int proYOffset = 64;    // "PRO" entra desde abajo

// Posiciones finales ajustables
const int LOGO_FINAL_X = 4;   // Posición final X del logo
const int HIRI_FINAL_X = 48;  // Posición final X de HIRI
const int PRO_FINAL_X = 106;  // Posición final X de PRO (ajústalo aquí)
const int HIRI_FINAL_Y = 44;  // Posición final Y de HIRI
const int PRO_FINAL_Y = 52;   // Posición final Y de PRO (ajústalo aquí)

// —————— Configuración hardware ——————
#define PIN_NEOPIXEL 12
#define NUMPIXELS 1
Adafruit_NeoPixel pixels(NUMPIXELS, PIN_NEOPIXEL, NEO_GRB + NEO_KHZ800);

#define BAT_PIN 35
#define LED_PIN 12

#define BUTTON_PIN_1 19  // Ciclar menú
#define BUTTON_PIN_2 23  // Selección

#define PMS_TX 5
#define PMS_RX 18
SoftwareSerial pmsSerial(PMS_TX, PMS_RX);

RTC_DS3231 rtc;
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R2, /* reset=*/U8X8_PIN_NONE);
OneButton btn1(BUTTON_PIN_1, true);
OneButton btn2(BUTTON_PIN_2, false, false);

const char* Version = "Version 0.01";
// —————— Menús ——————
/*

*/
struct Menu {
  const char** items;
  const uint16_t* icons;  // ← Nuevo puntero a iconos
  uint8_t count;
};


const char* topItems[] = { "PM2.5", "Temperatura", "Humedad", "Empezar Muestreo", "OPCIONES" };  // 5
// Códigos de glifo (u8g2_font_open_iconic_all_1x_t)
const uint16_t topIcons[] = {
  0,       // null
  0,       // null
  0,       // null
  0x01a5,  // muestreo
  0x0192   // opciones
};

const char* SubItems[] = { "Mensajes", "Configuracion", "Informacion", "Volver" };  // 4
// Códigos de glifo (u8g2_font_open_iconic_all_1x_t)
const uint16_t SubIcons[] = {
  0x00EC,  // ✉️  Mensajes
  0x015b,  // ⚙️  Configuración
  0x0185,  // ℹ️  Información
  0x01A9   // ←  Volver
};
// Menú de “Mensajes”
const char* msgItems[] = { "Camion", "Humo", "Construccion", "Volver" };
const uint16_t msgIcons[] = {
  0x2A1,  // 🚚 Camión
  0x26C,  // 💨 Humo
  0x09E,  // 🏗️ Construcción
  0x01A9  // ←   Volver
};

// Menú de “Configuración”
const char* cfgItems[] = { "REDES", "GUARDADO", "RTC", "Reiniciar", "Volver" };
const uint16_t cfgIcons[] = {
  0x01CC,  // redes
  0x0176,  // 💾 Guardado (ejemplo)
  0x01CB,  // ⚙️ Función 3
  0x00D5,  // ↻   Reiniciar
  0x01A9   // ←   Volver
};

// Menú de “Información”
const char* infoItems[] = { "Version", "Bateria", "Memoria", "Volver" };
const uint16_t infoIcons[] = {
  0x85,  // 🆔 Versión
  0xD1,  // 🔋 Batería  (u8g2_font_streamline_all_t, código 0x00DB)
  0x93,  // 💾 Memoria (ejemplo)
  0x1A9  // ←   Volver
};       // 4

Menu menus[] = {
  { topItems, topIcons, sizeof(topItems) / sizeof(topItems[0]) },  // { topItems, nullptr, sizeof(topItems) / sizeof(topItems[0]) }, estructura sin iconos
  { SubItems, SubIcons, sizeof(SubItems) / sizeof(SubItems[0]) },
  { msgItems, msgIcons, sizeof(msgItems) / sizeof(msgItems[0]) },
  { cfgItems, cfgIcons, sizeof(cfgItems) / sizeof(cfgItems[0]) },
  { infoItems, infoIcons, sizeof(infoItems) / sizeof(infoItems[0]) }
};

uint8_t menuDepth = 0;  // Nivel de menú: 0 = principal, 1 = submenu, 2+ = submenus específicos
uint8_t menuIndex = 0;  // Índice seleccionado dentro del nivel actual

// —————— Variables sensores y batería ——————
unsigned int PMS2_5 = 0;
float tempe = 0.0, humi = 0.0;
const int NUM_SAMPLES = 30;
const float alpha = 0.01;
float batteryVoltageAverage = 0;
unsigned long lastPmsMillis = 0;

// —————— Prototipos ——————
String getHora();
// —————— ISRs ——————
bool btn1Flag = false;
bool btn2Flag = false;

void IRAM_ATTR isr_btn1() {
  btn1Flag = true;
}
void IRAM_ATTR isr_btn2() {
  btn2Flag = true;
}

void setup() {

  Serial.begin(115200);
  pmsSerial.begin(9600);
  pixels.begin();
  // NeoPixel indicador
  pixels.setPixelColor(0, pixels.Color(0, 150, 150));
  pixels.show();
  delay(500);
  Wire.begin();
  u8g2.begin();
  // Ejecutar la animación
  while (logoXOffset < LOGO_FINAL_X || hiriXOffset > HIRI_FINAL_X || proYOffset > PRO_FINAL_Y) {
    // Logo se mueve hacia el centro desde la izquierda
    if (logoXOffset < LOGO_FINAL_X) {
      logoXOffset += 4;  // Movimiento hacia la derecha
    }

    // "HIRI" se mueve hacia el centro desde la derecha
    if (hiriXOffset > HIRI_FINAL_X) {
      hiriXOffset -= 4;  // Movimiento hacia la izquierda
    }

    // "PRO" sube desde abajo más lentamente
    if (proYOffset > PRO_FINAL_Y) {
      proYOffset -= 1;  // Velocidad reducida a 1 píxel por frame
    }
    drawAnimation();
    delay(20);  // ~50 FPS
  }
  // u8g2.setFont(u8g2_font_6x10_tr);  // Fuente muy pequeña para PRO
  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(60, 9, Version);
  u8g2.sendBuffer();
  delay(3000);
  u8g2.clearBuffer();
  if (!rtc.begin()) Serial.println("RTC no encontrado");
  if (rtc.lostPower()) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

  pinMode(LED_PIN, OUTPUT);
  pinMode(BAT_PIN, INPUT);
  pinMode(BUTTON_PIN_1, INPUT_PULLUP);
  pinMode(BUTTON_PIN_2, INPUT_PULLUP);

  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN_1), isr_btn1, FALLING);
  //attachInterrupt(digitalPinToInterrupt(BUTTON_PIN_2), isr_btn2, FALLING);
  // Configurar botones
  btn1.attachClick(cycleMenu);
  // btn2.enableInterrupt();
  btn2.setPressTicks(500);  // Tiempo para considerar pulsación larga (500 ms)
  btn2.attachClick(selectShort);
  btn2.attachLongPressStart(selectLong);

  // Calibrar batería inicial
  float sum = 0;
  for (int i = 0; i < NUM_SAMPLES; i++) {
    sum += analogRead(BAT_PIN) / 4095.0 * 3.3 * 2.0 * 1.15;
    delay(2);
  }
  batteryVoltageAverage = sum / NUM_SAMPLES;
}
bool deep1 = false;
void loop() {
  // Después de terminar la secuencia de parpadeo, volver al estado de indicar niveles de MP
  uint8_t redValue, greenValue;
  if (PMS2_5 <= 50) {
    // Interpolar entre verde y rojo según los niveles de MP2.5
    redValue = map(PMS2_5, 0, 50, 0, 255);
    greenValue = map(PMS2_5, 0, 50, 255, 0);
  } else {
    // Si el nivel de MP2.5 es mayor a 50, encender el LED en rojo
    redValue = 255;
    greenValue = 0;
  }
  pixels.setPixelColor(0, pixels.Color(redValue, greenValue, 0));
  pixels.show();

  // Procesar botones con debounce
  if (btn1Flag) {
    cycleMenu();
    delay(200);
    btn1Flag = false;
  }

  if (btn2Flag) {
    btn2.tick();
    selectShort();
    delay(200);
    btn2Flag = false;
  }

  // Leer PMS cada 3 segundos
  if (millis() - lastPmsMillis >= 3000) {
    lastPmsMillis = millis();
    readSensors();
    // Debug
    Serial.print(getHora()+" "+getDate());
    Serial.printf(" PM2.5=%u T=%.1f H=%.1f Bat=%.2fV\n", PMS2_5, tempe, humi, batteryVoltageAverage);
  }

  // Suavizar batería
  float sumB = 0;
  for (int i = 0; i < NUM_SAMPLES; i++) {
    sumB += analogRead(BAT_PIN) / 4095.0 * 3.3 * 2.0 * 1.15;
  }
  batteryVoltageAverage = batteryVoltageAverage * (1 - alpha) + (sumB / NUM_SAMPLES) * alpha;

  // Botones
  btn1.tick();
  btn2.tick();

  // Actualizar UI
  updateDisplay();

}

// ——— Funciones de botones ———
void cycleMenu() {
  Serial.print("DEBUG: cycleMenu menu depth: ");
  Serial.print(menuDepth);
  Serial.print(", menu index: ");
  Serial.println(menuIndex);
  // Ciclar a través de las opciones del menú actual
  menuIndex = (menuIndex + 1) % menus[menuDepth].count;
}

void selectShort() {
  Serial.println("DEBUG: selectShort invoked");
  Serial.printf("DEBUG: menuDepth=%u, menuIndex=%u\n", menuDepth, menuIndex);

  // Click corto: entrar en submenú o ejecutar acción
  if (menuDepth == 0) {
    // En el menú principal
    if (menuIndex == 3) {  // Opción muestreo
      handleMUESTREO();
    }

    if (menuIndex == 4) {  // Opción "Submenu"
      menuDepth = 1;       // Ir al submenú
      menuIndex = 0;       // Primer ítem
      return;
    }

    // Si estamos en los primeros 3 elementos (sensores), solo muestra los valores
  } else if (menuDepth == 1) {

    // En el submenú principal
    if (menuIndex == 0) {  // Mensajes
      menuDepth = 2;       // Ir al submenú de mensajes
      menuIndex = 0;
    } else if (menuIndex == 1) {  // Configuración
      menuDepth = 3;              // Ir al submenú de configuración
      menuIndex = 0;
    } else if (menuIndex == 2) {  // Información
      menuDepth = 4;              // Ir al submenú de información
      menuIndex = 0;
    } else if (menuIndex == 3) {  // Volver
      handleBack();
    }
  } else if (menuDepth == 2) {
    // En submenú de mensajes
    if (menuIndex == 0) {
      handleTruck();
    } else if (menuIndex == 1) {
      handleSmoke();
    } else if (menuIndex == 2) {
      handleConstruction();
    } else if (menuIndex == 3) {
      menuDepth = 1;  // Volver al submenú principal
      menuIndex = 0;
    }
  } else if (menuDepth == 3) {
    // En submenú de configuración
    if (menuIndex == 0) {
      handleCfg1();
    } else if (menuIndex == 1) {
      handleCfg2();
    } else if (menuIndex == 2) {
      handleCfg3();
    } else if (menuIndex == 3) {
      handleRestart();
    } else if (menuIndex == 4) {
      menuDepth = 1;  // Volver al submenú principal
      menuIndex = 0;
    }

  } else if (menuDepth == 4) {
    // En submenú de información
    if (menuIndex == 0) {
      handleVersion();
    } else if (menuIndex == 1) {
      handleBattery();
    } else if (menuIndex == 2) {
      handleMemory();
    } else if (menuIndex == 3) {
      menuDepth = 1;  // Volver al submenú principal
      menuIndex = 0;
    }
  }
}


void selectLong() {
  Serial.println("DEBUG: selectLong invoked");
  Serial.printf("DEBUG: menuDepth=%u, menuIndex=%u\n", menuDepth, menuIndex);
  // Pulsación larga: si estamos en el menú principal y en SubMenu (índice 3),
  // ir al submenú. Si estamos en cualquier otro nivel, volver al principal
  deep1 = !deep1;
  if (deep1 == true) {
    menuDepth = 1;  // Ir al submenú
    menuIndex = 0;  // Primer ítem
  } else {
    handleBack();
  }
  btn2Flag = false;
  delay(1000);
  btn2.reset();  // limpia cualquier posible click registrado
}

// ——— Lectura sensores PMS ———
void readSensors() {
  if (pmsSerial.available() >= 32) {
    uint8_t buf[32];
    for (int i = 0; i < 32; i++) buf[i] = pmsSerial.read();
    uint16_t sum = 0;
    for (int i = 0; i < 30; i++) sum += buf[i];
    uint16_t crc = (buf[30] << 8) | buf[31];
    if (sum == crc) {
      PMS2_5 = (buf[12] << 8) | buf[13];
      tempe = ((buf[24] << 8) | buf[25]) / 10.0;
      humi = ((buf[26] << 8) | buf[27]) / 10.0;
    }
  }
}

// ——— Cálculo % batería ———
int calcBatteryPercent(float v) {
  if (v >= 4.1) return 100;
  if (v <= 3.2) return 0;
  return (int)((v - 3.2) / 0.9 * 100);
}

// ——— UI ———
void drawBatteryDynamic(int xPos, int yPos, float v) {
  int pct = calcBatteryPercent(v);
  float frac = pct / 100.0;
  const uint8_t w = 9, h = 6, tip = 2;
  // Posición ajustable
  uint8_t x = xPos;
  uint8_t y = yPos;
  // Contorno y terminal
  u8g2.drawFrame(x, y, w, h);
  u8g2.drawBox(x + w, y + 2, tip, h - 4);

  // Nivel interno o icono de carga crítica
  if (pct == 0) {
    // si es 0 ponemos la C
    u8g2.setFont(u8g2_font_5x7_tf);
    char s = 'C';
    u8g2.setCursor(x - 6, y + h);
    u8g2.print(s);

    u8g2.drawLine(x + 4, y + 1, x + 2, y + 3);
    u8g2.drawLine(x + 2, y + 3, x + 5, y + 3);
    u8g2.drawLine(x + 5, y + 3, x + 3, y + 5);
  } else {
    u8g2.drawBox(x + 1, y + 1, (w - 2) * frac, h - 2);
    // Porcentaje de batería
    u8g2.setFont(u8g2_font_5x7_tf);
    char s[6];
    sprintf(s, "%d%%", pct);
    int tw = u8g2.getStrWidth(s);
    u8g2.setCursor(x - tw - 2, y + h);
    u8g2.print(s);
  }
}

void drawHeader() {
  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(0, 9, getHora().c_str());
  u8g2.setFont(u8g2_font_open_iconic_all_1x_t);
  u8g2.drawGlyph(85, 9, 0x00F8);
  u8g2.drawGlyph(75, 9, 0x00D1);
  drawBatteryDynamic(115, 3, batteryVoltageAverage);
}

void drawFooterCircles(uint8_t cnt, uint8_t sel) {
  const uint8_t dia = 4, sp = 8;
  uint8_t totalW = cnt * dia + (cnt - 1) * sp;
  int16_t sx = (128 - totalW) / 2;
  for (uint8_t i = 0; i < cnt; i++) {
    uint8_t x = sx + i * (dia + sp);
    if (i == sel) u8g2.drawDisc(x + dia / 2, 59, dia / 2);
    else u8g2.drawCircle(x + dia / 2, 59, dia / 2);
  }
}

void drawSensorValue(uint8_t idx) {
  char buf[16];
  String baseF = "";
  if (idx == 0) {
    sprintf(buf, "%u", PMS2_5);
    baseF = "PM 2.5";
  } else if (idx == 1) {
    dtostrf(tempe, 0, 1, buf);
    baseF = "Temperatura";
  } else if (idx == 2) {
    dtostrf(humi, 0, 1, buf);
    baseF = "Humedad";
  }
  u8g2.setFont(u8g2_font_logisoso24_tn);
  int w = u8g2.getStrWidth(buf);
  u8g2.drawStr((128 - w) / 2, 43, buf);
  const char* lblPtr = baseF.c_str();
  u8g2.setFont(u8g2_font_5x7_tf);
  int wLbl = u8g2.getStrWidth(lblPtr);
  u8g2.drawStr((128 - wLbl) / 2, 53, lblPtr);
}

void drawMenuItemWithIcon(uint8_t depth, uint8_t idx) {
  const char* txt = menus[depth].items[idx];
  const uint16_t* ic = menus[depth].icons;

  // 0) Definir posición de la línea de texto
  u8g2.setFont(u8g2_font_6x12_tf);
  const uint8_t yText = 53;
  uint8_t textH = u8g2.getMaxCharHeight();

  // 1) Dibuja icono centrado y encima del texto
  if (ic) {
    //u8g2.setFont(u8g2_font_open_iconic_all_2x_t);
    u8g2.setFont(u8g2_font_streamline_all_t);
    uint8_t iconW = u8g2.getMaxCharWidth();
    uint8_t iconH = u8g2.getMaxCharHeight();
    // Centrar horizontalmente
    uint8_t xIcon = (128 - iconW) / 2;
    // Colocar la línea de base del icono justo -8 pixeles 'textH/2' píxeles por encima del baseline del texto
    uint8_t yIcon = (yText - (textH / 2)) - 8;
    u8g2.drawGlyph(xIcon, yIcon, ic[idx]);
  }

  // 2) Dibuja texto centrado horizontalmente en yText
  u8g2.setFont(u8g2_font_6x12_tf);
  int tw = u8g2.getStrWidth(txt);
  uint8_t xText = (128 - tw) / 2;
  u8g2.drawStr(xText, yText, txt);
}

void updateDisplay() {
  u8g2.clearBuffer();
  drawHeader();

  // Mostrar menú según nivel
  if (menuDepth == 0) {  //primer nivel el nivel basico
    // Menú principal
    if (menuIndex < 3) {  //de los primeros 3 pm 2.5 , tempareuta , humedad
      // Mostrar valor del sensor
      drawSensorValue(menuIndex);  //rota entre sensor menu
    } else {
      //drawMenuItem(menus[menuDepth].items[menuIndex]);//la funcion dibuja el nombre del item en funcion del deep e index
      drawMenuItemWithIcon(menuDepth, menuIndex);
    }
    drawFooterCircles(menus[menuDepth].count, menuIndex);
  } else {  //todo los demas
    // Mostrar cualquier submenú (incluido SubItems)
    //drawMenuItem(menus[menuDepth].items[menuIndex]);//la funcion dibuja el nombre del item en funcion del deep e index
    drawMenuItemWithIcon(menuDepth, menuIndex);

    drawFooterCircles(menus[menuDepth].count, menuIndex);
  }

  u8g2.sendBuffer();
}

// ——— Manejadores de acciones ———
void handleMUESTREO() {
  u8g2.clearBuffer();
  drawHeader();
  const char* t = "Guardando DATOS";
  int w = u8g2.getStrWidth(t);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr((128 - w) / 2, 23, t);
  drawFooterCircles(menus[menuDepth].count, menuIndex);
  u8g2.sendBuffer();
  delay(1500);
}
void handleTruck() {
  u8g2.clearBuffer();
  drawHeader();
  const char* t = "Funcion Camion";
  int w = u8g2.getStrWidth(t);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr((128 - w) / 2, 23, t);
  drawFooterCircles(menus[menuDepth].count, menuIndex);
  u8g2.sendBuffer();
  delay(1500);
}

void handleSmoke() {
  u8g2.clearBuffer();
  drawHeader();
  const char* t = "Funcion HUMO";
  int w = u8g2.getStrWidth(t);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr((128 - w) / 2, 23, t);
  drawFooterCircles(menus[menuDepth].count, menuIndex);
  u8g2.sendBuffer();
  delay(1500);
}

void handleConstruction() {
  u8g2.clearBuffer();
  drawHeader();
  const char* t = "CONSTRUCCION";
  int w = u8g2.getStrWidth(t);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr((128 - w) / 2, 23, t);
  drawFooterCircles(menus[menuDepth].count, menuIndex);
  u8g2.sendBuffer();
  delay(1500);
}

void handleCfg1() {
  u8g2.clearBuffer();
  drawHeader();
  const char* t = "Función 1";
  int w = u8g2.getStrWidth(t);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr((128 - w) / 2, 23, t);
  drawFooterCircles(menus[menuDepth].count, menuIndex);
  u8g2.sendBuffer();
  delay(1500);
}

void handleCfg2() {
  u8g2.clearBuffer();
  drawHeader();
  const char* t = "Función 2";
  int w = u8g2.getStrWidth(t);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr((128 - w) / 2, 23, t);
  drawFooterCircles(menus[menuDepth].count, menuIndex);
  u8g2.sendBuffer();
  delay(1500);
}

void handleCfg3() {
  u8g2.clearBuffer();
  drawHeader();
  const char* t = "Función 3";
  int w = u8g2.getStrWidth(t);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr((128 - w) / 2, 23, t);
  drawFooterCircles(menus[menuDepth].count, menuIndex);
  u8g2.sendBuffer();
  delay(1500);
}

void handleVersion() {
  u8g2.clearBuffer();
  drawHeader();
  int w = u8g2.getStrWidth(Version);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr((128 - w) / 2, 23, Version);
  drawFooterCircles(menus[menuDepth].count, menuIndex);
  u8g2.sendBuffer();
  delay(1500);
}

void handleBattery() {
  u8g2.clearBuffer();
  drawHeader();
  char buffer[20];
  sprintf(buffer, "%.2fV (%d%%)", batteryVoltageAverage, calcBatteryPercent(batteryVoltageAverage));
  int w = u8g2.getStrWidth(buffer);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr((128 - w) / 2, 23, buffer);
  drawFooterCircles(menus[menuDepth].count, menuIndex);
  u8g2.sendBuffer();
  delay(1500);
}

void handleMemory() {
  u8g2.clearBuffer();
  drawHeader();
  char buffer[20];
  sprintf(buffer, "Libre: %d KB", ESP.getFreeHeap() / 1024);
  int w = u8g2.getStrWidth(buffer);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr((128 - w) / 2, 23, buffer);
  drawFooterCircles(menus[menuDepth].count, menuIndex);
  u8g2.sendBuffer();
  delay(1500);
}

void handleBack() {
  menuDepth = 0;
  menuIndex = 0;
  deep1 = false;
}

void handleRestart() {
  ESP.restart();
}

String getHora() {
  DateTime now = rtc.now();
  char buf[9];
  sprintf(buf, "%02d:%02d:%02d", now.hour(), now.minute(), now.second());
  return String(buf);
}
String getDate() {
  DateTime now = rtc.now();          // Current RTC value
  char buf[11];                      // "DD/MM/YYYY" + null = 11 bytes
  sprintf(buf, "%02d/%02d/%04d",
          now.day(),                 // DD
          now.month(),               // MM
          now.year());               // YYYY
  return String(buf);
}