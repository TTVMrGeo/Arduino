import asyncio
from bleak import BleakScanner, BleakClient
from bleak.exc import BleakError

DEVICE_NAME = "ESP32 Keypad Controller"
SERVICE_UUID = "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
CHARACTERISTIC_UUID = "beb5483e-36e1-4688-b7f5-ea07361b26a8"

class BLEClient:
    def __init__(self):
        self.client = None
        self.connected = False

    async def connect(self):
        print("⌛ Scanning for BLE devices...")
        
        try:
            device = await BleakScanner.find_device_by_name(DEVICE_NAME, timeout=15.0)
            if device is None:
                print("❌ Device not found")
                return False
                
            print(f"🔍 Found device: {device.name} ({device.address})")
            print("🔗 Connecting...")
            
            self.client = BleakClient(device)
            await self.client.connect(timeout=20.0)
            
            # Verify service and characteristic (updated for newer Bleak versions)
            services = self.client.services
            if not services:
                raise BleakError("No services found")
                
            service = services.get_service(SERVICE_UUID)
            if not service:
                raise BleakError(f"Service {SERVICE_UUID} not found")
                
            char = service.get_characteristic(CHARACTERISTIC_UUID)
            if not char:
                raise BleakError(f"Characteristic {CHARACTERISTIC_UUID} not found")
                
            # Check write permissions
            if "write" not in char.properties:
                raise BleakError("Characteristic doesn't support writing")
                
            print("✅ Connected and verified")
            self.connected = True
            
            # Enable notifications
            await self.client.start_notify(CHARACTERISTIC_UUID, self.handle_notification)
            print("🔔 Notifications enabled - Ready to communicate")
            return True
            
        except Exception as e:
            print(f"❌ Connection failed: {str(e)}")
            if self.client:
                await self.client.disconnect()
            self.connected = False
            return False
 
    async def send_command(self, data):
        try:
            if not self.connected or not self.client.is_connected:
                print("⚠️ Not connected to device")
                return False
                
            print(f"📤 Sending: {data}")
            await self.client.write_gatt_char(
                CHARACTERISTIC_UUID, 
                data.encode('utf-8'),
                response=True  # Try False if this fails
            )
            return True
            
        except Exception as e:
            print(f"⚠️ Write failed: {str(e)}")
            self.connected = False
            return False

    def handle_notification(self, sender, data):
        try:
            msg = data.decode('utf-8')
            print(f"📨 Received: {msg}")
        except Exception as e:
            print(f"⚠️ Notification decode error: {str(e)}")

    async def disconnect(self):
        if self.client and self.client.is_connected:
            try:
                await self.client.stop_notify(CHARACTERISTIC_UUID)
            except:
                pass
            await self.client.disconnect()
        self.connected = False
        print("Disconnected")

async def main():
    ble = BLEClient()
    connected = await ble.connect()
    
    if not connected:
        return
    
    try:
        while True:
            command = input("Enter command (or 'quit' to exit): ").strip()
            if command.lower() == 'quit':
                break
            if command:
                await ble.send_command(command)
    finally:
        await ble.disconnect()

if __name__ == "__main__":
    asyncio.run(main())