#include <NimBLEDevice.h>
#include <Preferences.h>
#include <Keypad.h>

// BLE Service and Characteristic UUIDs (using your values)
#define SERVICE_UUID        "12345678-1234-1234-1234-1234567890ab"
#define CMD_CHAR_UUID       "abcd1234-ab12-cd34-ef56-abcdef123456"
#define RESP_CHAR_UUID      "abcd5678-ab12-cd34-ef56-abcdef123456"

// Device name (using your value)
#define DEVICE_NAME         "ESP32_StreamDeck"

// Keypad configuration (using your pinout)
const byte ROWS = 3; // Three rows
const byte COLS = 4; // Four columns
byte rowPins[ROWS] = {26, 25, 33};
byte colPins[COLS] = {13, 12, 14, 27};

// Define the keymap
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'}
};

// Create the keypad
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// NVS namespace for storing button configurations
Preferences preferences;

// BLE objects
BLEServer* pServer = nullptr;
BLEService* pService = nullptr;
BLECharacteristic* pCmdCharacteristic = nullptr;
BLECharacteristic* pRespCharacteristic = nullptr;

// Button configurations
String buttonConfigs[ROWS * COLS];

// BLE connection status
bool deviceConnected = false;
bool oldDeviceConnected = false;

// Forward declarations
void processCommand(String command);
void sendResponse(String message);

// BLE Server Callbacks
class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer, ble_gap_conn_desc* desc) {
        deviceConnected = true;
        Serial.println("Device connected");
    };

    void onDisconnect(BLEServer* pServer) {
        deviceConnected = false;
        Serial.println("Device disconnected");
        // Restart advertising
        NimBLEDevice::startAdvertising();
    }
};

// Command Characteristic Callbacks
class CommandCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* pCharacteristic) {
        std::string value = pCharacteristic->getValue();
        if (value.length() > 0) {
            // Create a buffer with null termination
            char* buf = new char[value.length() + 1];
            memcpy(buf, value.data(), value.length());
            buf[value.length()] = '\0';
            
            String command = String(buf);
            delete[] buf;
            
            Serial.print("Received command: ");
            Serial.println(command);
            
            processCommand(command);
        }
    }
};

void setup() {
    Serial.begin(115200);
    
    // Initialize NVS
    preferences.begin("streamdeck", false);
    
    // Load saved button configurations
    for (int i = 0; i < ROWS * COLS; i++) {
        String key = "BTN" + String(i+1);
        buttonConfigs[i] = preferences.getString(key.c_str(), "");
        Serial.print(key + " config: ");
        Serial.println(buttonConfigs[i]);
    }
    
    // Initialize BLE
    initBLE();
}

void loop() {
    // Handle BLE connection status
    if (!deviceConnected && oldDeviceConnected) {
        delay(500);
        pServer->startAdvertising();
        Serial.println("Restarted advertising");
        oldDeviceConnected = deviceConnected;
    }
    if (deviceConnected && !oldDeviceConnected) {
        Serial.println("New connection established");
        oldDeviceConnected = deviceConnected;
    }
    
    // Check for keypad presses
    char key = keypad.getKey();
    if (key) {
        handleKeyPress(key);
    }
    
    // Small delay to prevent WDT reset
    delay(10);
}

void initBLE() {
  NimBLEDevice::init(DEVICE_NAME);  // Set to empty to avoid internal confusion
  NimBLEDevice::setDeviceName(DEVICE_NAME);  // Set proper name
  NimBLEDevice::setMTU(512); // Set MTU size to 512 bytes

  pServer = NimBLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  pService = pServer->createService(SERVICE_UUID);

  pCmdCharacteristic = pService->createCharacteristic(CMD_CHAR_UUID, NIMBLE_PROPERTY::WRITE);
  pCmdCharacteristic->setCallbacks(new CommandCallbacks());

  pRespCharacteristic = pService->createCharacteristic(RESP_CHAR_UUID, NIMBLE_PROPERTY::NOTIFY);

  pService->start();

  NimBLEAdvertising* pAdvertising = NimBLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  
  // Explicitly include name in advertising or scan response
  NimBLEAdvertisementData advData;
  advData.setName(DEVICE_NAME);  // Must set this explicitly!
  advData.addServiceUUID(SERVICE_UUID);

  NimBLEAdvertisementData scanData;
  scanData.setName(DEVICE_NAME);  // Include in scan response too

  pAdvertising->setAdvertisementData(advData);
  pAdvertising->setScanResponseData(scanData);

  pAdvertising->enableScanResponse(true);
  pAdvertising->setMinInterval(0x20);
  pAdvertising->setMaxInterval(0x40);

  NimBLEDevice::startAdvertising();
  Serial.println("BLE Advertising Started");
}



void processCommand(String command) {
    Serial.println("Entering processCommand");
    Serial.print("Raw command: ");
    Serial.println(command);

    // Command format: BTN1=key:A; or BTN1=command:volume_up;
    int equalsPos = command.indexOf('=');
    if (equalsPos == -1) return;
    
    String btnStr = command.substring(0, equalsPos);
    String actionStr = command.substring(equalsPos + 1);
    
    // Remove semicolon if present
    if (actionStr.endsWith(";")) {
        actionStr = actionStr.substring(0, actionStr.length() - 1);
    }
    
    // Validate button name (BTN1 to BTN12)
    if (!btnStr.startsWith("BTN") || btnStr.length() < 4) {
        sendResponse("ERROR: Invalid button name");
        return;
    }
    
    int btnNum = btnStr.substring(3).toInt();
    if (btnNum < 1 || btnNum > (ROWS * COLS)) {
        sendResponse("ERROR: Button number out of range");
        return;
    }
    
    // Validate action (must start with "key:" or "command:")
    if (!actionStr.startsWith("key:") && !actionStr.startsWith("command:")) {
        sendResponse("ERROR: Invalid action format");
        return;
    }
    
    // Save the configuration
    int btnIndex = btnNum - 1; // Convert to 0-based index
    buttonConfigs[btnIndex] = actionStr;
    
    // Save to NVS
    preferences.putString(btnStr.c_str(), actionStr);
    
    // Send confirmation
    sendResponse(btnStr + " configured: " + actionStr);
}

void handleKeyPress(char key) {
    // Find which button was pressed
    int btnNum = 0;
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            btnNum++;
            if (keys[r][c] == key) {
                // Found the pressed key
                int btnIndex = btnNum - 1;
                String config = buttonConfigs[btnIndex];
                
                if (config.length() == 0) {
                    Serial.print("Button ");
                    Serial.print(btnNum);
                    Serial.print(" (");
                    Serial.print(key);
                    Serial.println(") pressed - no configuration");
                    return;
                }
                
                Serial.print("Button ");
                Serial.print(btnNum);
                Serial.print(" (");
                Serial.print(key);
                Serial.print(") pressed - action: ");
                Serial.println(config);
                
                // Send the button press notification
                String response = "BTN" + String(btnNum) + "=";
                
                if (config.startsWith("key:")) {
                    response += config.substring(4);
                } else if (config.startsWith("command:")) {
                    response += config.substring(8);
                }
                
                sendResponse(response);
                return;
            }
        }
    }
}

void sendResponse(String message) {
    if (deviceConnected && pRespCharacteristic) {
        pRespCharacteristic->setValue(message.c_str());
        pRespCharacteristic->notify();
        Serial.print("Sent response: ");
        Serial.println(message);
    }
}