#define TINY_GSM_MODEM_SIM800
#define SerialMon Serial
#define SerialAT Serial1
#define TINY_GSM_DEBUG SerialMon
#define GSM_PIN ""


#include <TinyGsmClient.h>
#include <TinyGPSPlus.h>

// ================= OWNER =================
#define ADMIN_NUMBER "+************"

// ================= SIM800 =================
#define MODEM_RST 5
#define MODEM_PWKEY 4
#define MODEM_POWER_ON 23
#define MODEM_RX 26
#define MODEM_TX 27

// ================= GPS =================
#define GPS_RX 14
#define GPS_TX 12
#define GPS_BAUD 9600
#define LED_PIN 13
TinyGPSPlus gps;
HardwareSerial gpsSerial(2);

// ================= MODEM =================
TinyGsm modem(SerialAT);
TinyGsmClient client(modem);

// ================= SMS VARS =================
bool isReceivingMessage = false;
String received_message = "";
String sender_number = "";

// =========================================================

void setup() {
  SerialMon.begin(115200);
  delay(1000);

  pinMode(MODEM_PWKEY, OUTPUT);
  pinMode(MODEM_RST, OUTPUT);
  pinMode(MODEM_POWER_ON, OUTPUT);
  pinMode(LED_PIN,OUTPUT);
  digitalWrite(LED_PIN,HIGH);

  digitalWrite(MODEM_PWKEY, LOW);
  digitalWrite(MODEM_RST, HIGH);
  digitalWrite(MODEM_POWER_ON, HIGH);

  SerialAT.begin(9600, SERIAL_8N1, MODEM_RX, MODEM_TX);
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX, GPS_TX);

  SerialMon.println("Initializing modem...");
  modem.restart();

  modem.waitForNetwork();
  modem.sendAT("+CMGF=1");
  delay(500);
  SerialAT.print("AT+CNMI=2,2,0,0,0\r");

  modem.sendSMS(ADMIN_NUMBER, "Device ready");
  SerialMon.println("READY SMS SENT");
  
}


// =========================================================

void loop() {

  // GPS READ
  while (gpsSerial.available()) {
    gps.encode(gpsSerial.read());
  }

  // SMS READ
  static bool waitingForText = false;
  static String lastSender = "";

  while (SerialAT.available()) {
    String line = SerialAT.readStringUntil('\n');
    line.trim();

    SerialMon.println("UART >> " + line); // DEBUG – vidi što stvarno dolazi

    if (line.startsWith("+CMT:")) {
      lastSender = extractPhoneNumber(line);
      waitingForText = true;
    }
    else if (waitingForText && line.length() > 0) {
      waitingForText = false;

      String msg = line;
      msg.toLowerCase();

      handleSms(lastSender, msg);
    }
  }
}

// =========================================================

void handleSms(String number, String msg) {

  if (number != ADMIN_NUMBER) {
    modem.sendSMS(number, "Unauthorized number");
    return;
  }

  if (msg == "status") {
    sendStatusSMS(number);
  }
  else if (msg == "gps") {
    sendGPSSMS(number);
  }
  else {
    modem.sendSMS(number, "Commands:\nstatus\ngps");
  }
}

// =========================================================

void sendStatusSMS(String number) {
  int signal = modem.getSignalQuality();
  String op = modem.getOperator();

  String msg =
    "Status: ONLINE\n"
    "Operator: " + op + "\n"
    "Signal: " + String(signal) + "/31";

  modem.sendSMS(number, msg);
}

// =========================================================

void sendGPSSMS(String number) {

  if (!gps.location.isValid()) {
    modem.sendSMS(number, "GPS not fixed yet");
    return;
  }

  double lat = gps.location.lat();
  double lon = gps.location.lng();

  String maps =
    "GPS Location:\n"
    "https://maps.google.com/?q=" +
    String(lat, 6) + "," + String(lon, 6) + "\n"
    "Sat: " + String(gps.satellites.value()) +
    " HDOP: " + String(gps.hdop.hdop());

  modem.sendSMS(number, maps);
}

// =========================================================

String extractPhoneNumber(String response) {
  int s = response.indexOf("\"") + 1;
  int e = response.indexOf("\",", s);
  return response.substring(s, e);
}