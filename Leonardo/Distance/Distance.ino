#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Define pins for ultrasonic sensor
const int trigPin = 7;
const int echoPin = 8;

// Define pin for touch sensor
const int touchPin = 6;  // Change this to the pin you're using for the touch sensor

// OLED display settings
#define SCREEN_WIDTH 128 // OLED display width, in pixels
#define SCREEN_HEIGHT 64 // OLED display height, in pixels
#define OLED_RESET     -1 // Reset pin # (or -1 if sharing Arduino reset pin)
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

void setup() {
  // Initialize serial communication
  Serial.begin(9600);
  
  // Set pin modes for ultrasonic sensor
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(touchPin, INPUT);
  
  // Initialize OLED display
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
    Serial.println(F("SSD1306 allocation failed"));
    for(;;); // Don't proceed, loop forever
  }
  
  // Clear the display
  display.clearDisplay();
  display.display();
  
  // Display initial message
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,0);
  display.println("Distance Meter");
  display.display();
  delay(2000);
}

void loop() {
  // Check if touch sensor is activated
  if (digitalRead(touchPin) == HIGH) {
    Serial.println("Quitting!");
    display.clearDisplay();
    display.setTextSize(2);
    display.setCursor(0,20);
    display.println("Quitting!");
    display.display();
    delay(2000);
    display.clearDisplay();
    display.display();
    exit(0);
  }

  // Clear the trigPin
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  
  // Send 10 microsecond pulse to trigger the sensor
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  
  // Read the echoPin, returns the sound wave travel time in microseconds
  long duration = pulseIn(echoPin, HIGH);
  
  // Calculate distance (in cm)
  float distance = duration * 0.0343 / 2;
  
  // Print the distance to Serial Monitor
  Serial.print("Distance: ");
  Serial.print(distance);
  Serial.println(" cm");

  if (distance < 10) {
    display.clearDisplay();
    display.setCursor(0,0);
    display.setTextSize(1);
    display.println("Object detected");
    display.setCursor(0,20);
    display.setTextSize(2);
    display.println(String(distance*10) + "mm\naway");
    display.display();
    delay(5000);
  }
  else {
    display.clearDisplay();
    display.setTextSize(2);
    display.setCursor(0,30);
    display.print(distance);
    display.println(" cm");
    
    display.display();
  }
  
  // Delay between measurements
  delay(1000);
}