#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include <Keypad.h>
#include <EEPROM.h>

#define SERVICE_UUID        "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"

// Keypad configuration
const byte ROWS = 3;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'}
};
byte rowPins[ROWS] = {26, 25, 33};
byte colPins[COLS] = {13, 12, 14, 27};

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// EEPROM configuration
#define EEPROM_SIZE 4096
#define MAX_STRING_LENGTH 200
#define BUTTON_COUNT 12

// BLE variables
BLEServer *pServer;
BLEService *pService;
BLECharacteristic *pCharacteristic;
bool deviceConnected = false;
bool oldDeviceConnected = false;

// Forward declaration
String processCommand(String command);

class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
      deviceConnected = true;
      Serial.println("Device connected");
    };

    void onDisconnect(BLEServer* pServer) {
      deviceConnected = false;
      Serial.println("Device disconnected");
    }
};

class MyCharacteristicCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      String value = String(pCharacteristic->getValue().c_str());
      
      if (value.length() > 0) {
        Serial.print("Received command: ");
        Serial.println(value);
        
        String response = processCommand(value);
        
        if (deviceConnected) {
          pCharacteristic->setValue(response.c_str());
          pCharacteristic->notify();
        }
      }
    }
    
    void onRead(BLECharacteristic *pCharacteristic) {
      Serial.println("Characteristic read");
    }
};

// Convert key to button number (1-12)
int keyToButtonNumber(char key) {
  switch(key) {
    case '1': return 1;
    case '2': return 2;
    case '3': return 3;
    case 'A': return 10;
    case '4': return 4;
    case '5': return 5;
    case '6': return 6;
    case 'B': return 11;
    case '7': return 7;
    case '8': return 8;
    case '9': return 9;
    case 'C': return 12;
    default: return 0;
  }
}

// Save string to EEPROM for specific button
void saveButtonString(int buttonNum, String buttonString) {
  if (buttonNum < 1 || buttonNum > BUTTON_COUNT) {
    Serial.println("Invalid button number");
    return;
  }
  
  int address = (buttonNum - 1) * (MAX_STRING_LENGTH + 1);
  
  // Clear the area first
  for (int i = 0; i < MAX_STRING_LENGTH + 1; i++) {
    EEPROM.write(address + i, 0);
  }
  
  // Write the string length first
  int len = (buttonString.length() < MAX_STRING_LENGTH) ? buttonString.length() : MAX_STRING_LENGTH;
  EEPROM.write(address, len);
  
  // Write the string
  for (int i = 0; i < len; i++) {
    EEPROM.write(address + 1 + i, buttonString[i]);
  }
  
  EEPROM.commit();
  Serial.println("Button " + String(buttonNum) + " saved: " + buttonString);
}

// Load string from EEPROM for specific button
String loadButtonString(int buttonNum) {
  if (buttonNum < 1 || buttonNum > BUTTON_COUNT) {
    return "";
  }
  
  int address = (buttonNum - 1) * (MAX_STRING_LENGTH + 1);
  int len = EEPROM.read(address);
  
  if (len == 0 || len > MAX_STRING_LENGTH) {
    return "";
  }
  
  String result = "";
  for (int i = 0; i < len; i++) {
    result += char(EEPROM.read(address + 1 + i));
  }
  
  return result;
}

// Process commands from PC
String processCommand(String command) {
  command.trim();
  
  // Command format: "SET:BUTTON_NUM:STRING" or "GET:BUTTON_NUM" or "CLEAR:BUTTON_NUM"
  if (command.startsWith("SET:")) {
    int firstColon = command.indexOf(':', 4);
    if (firstColon == -1) {
      return "ERROR: Invalid SET format. Use SET:BUTTON_NUM:STRING";
    }
    
    String buttonStr = command.substring(4, firstColon);
    String buttonString = command.substring(firstColon + 1);
    
    int buttonNum = buttonStr.toInt();
    if (buttonNum < 1 || buttonNum > BUTTON_COUNT) {
      return "ERROR: Button number must be 1-12";
    }
    
    saveButtonString(buttonNum, buttonString);
    return "OK: Button " + String(buttonNum) + " set to: " + buttonString;
    
  } else if (command.startsWith("GET:")) {
    String buttonStr = command.substring(4);
    int buttonNum = buttonStr.toInt();
    
    if (buttonNum < 1 || buttonNum > BUTTON_COUNT) {
      return "ERROR: Button number must be 1-12";
    }
    
    String stored = loadButtonString(buttonNum);
    if (stored.length() == 0) {
      return "EMPTY: Button " + String(buttonNum) + " has no assigned string";
    }
    return "STORED: Button " + String(buttonNum) + " = " + stored;
    
  } else if (command.startsWith("CLEAR:")) {
    String buttonStr = command.substring(6);
    int buttonNum = buttonStr.toInt();
    
    if (buttonNum < 1 || buttonNum > BUTTON_COUNT) {
      return "ERROR: Button number must be 1-12";
    }
    
    saveButtonString(buttonNum, "");
    return "OK: Button " + String(buttonNum) + " cleared";
    
  } else if (command == "LIST") {
    String result = "BUTTONS:\n";
    for (int i = 1; i <= BUTTON_COUNT; i++) {
      String stored = loadButtonString(i);
      result += "Button " + String(i) + ": ";
      result += (stored.length() > 0) ? stored : "(empty)";
      result += "\n";
    }
    return result;
    
  } else if (command == "PING") {
    return "PONG";
  }
  
  return "ERROR: Unknown command. Use SET:BUTTON:STRING, GET:BUTTON, CLEAR:BUTTON, or LIST";
}

// Send button press to PC
void sendButtonPress(int buttonNum) {
  String buttonString = loadButtonString(buttonNum);
  
  if (buttonString.length() > 0) {
    String message = "BUTTON:" + String(buttonNum) + ":" + buttonString;
    
    if (deviceConnected) {
      pCharacteristic->setValue(message.c_str());
      pCharacteristic->notify();
      Serial.println("Sent: " + message);
    } else {
      Serial.println("Not connected - Button " + String(buttonNum) + " pressed: " + buttonString);
    }
  } else {
    Serial.println("Button " + String(buttonNum) + " pressed but no string assigned");
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("Starting ESP32 BLE Keypad Controller...");

  // Initialize EEPROM
  EEPROM.begin(EEPROM_SIZE);
  Serial.println("EEPROM initialized");

  // Initialize BLE
  BLEDevice::init("ESP32 Keypad Controller");
  
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  
  pService = pServer->createService(SERVICE_UUID);

  pCharacteristic = pService->createCharacteristic(
                      CHARACTERISTIC_UUID,
                      BLECharacteristic::PROPERTY_READ |
                      BLECharacteristic::PROPERTY_WRITE |
                      BLECharacteristic::PROPERTY_NOTIFY
                    );

  pCharacteristic->setCallbacks(new MyCharacteristicCallbacks());
  
  BLE2902 *p2902Descriptor = new BLE2902();
  p2902Descriptor->setNotifications(true);
  pCharacteristic->addDescriptor(p2902Descriptor);
  
  pCharacteristic->setValue("ESP32 Keypad Ready");
  
  pService->start();

  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  pAdvertising->setMinPreferred(0x06);
  pAdvertising->setMinPreferred(0x12);
  
  BLEDevice::startAdvertising();
  Serial.println("BLE advertising started");
  Serial.println("Waiting for client connection...");
  
  // Print current button assignments
  Serial.println("\nCurrent button assignments:");
  for (int i = 1; i <= BUTTON_COUNT; i++) {
    String stored = loadButtonString(i);
    if (stored.length() > 0) {
      Serial.println("Button " + String(i) + ": " + stored);
    }
  }
}

void loop() {
  // Handle BLE connection changes
  if (!deviceConnected && oldDeviceConnected) {
    delay(500);
    pServer->startAdvertising();
    Serial.println("Restarted advertising after disconnect");
    oldDeviceConnected = deviceConnected;
  }
  
  if (deviceConnected && !oldDeviceConnected) {
    oldDeviceConnected = deviceConnected;
    Serial.println("BLE client connected and ready");
  }
  
  // Check for keypad presses
  char key = keypad.getKey();
  if (key) {
    int buttonNum = keyToButtonNumber(key);
    Serial.println("Key pressed: " + String(key) + " (Button " + String(buttonNum) + ")");
    
    if (buttonNum > 0) {
      sendButtonPress(buttonNum);
    }
  }
  
  delay(50);
}