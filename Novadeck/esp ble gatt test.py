import asyncio
import threading
import tkinter as tk
from bleak import BleakScanner, BleakClient
from bleak.exc import BleakError

DEVICE_NAME = "ESP32 BLE Serial"
SERVICE_UUID = "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
CHARACTERISTIC_UUID = "beb5483e-36e1-4688-b7f5-ea07361b26a8"

class BLEApp:
    def __init__(self, master):
        self.master = master
        master.title("ESP32 BLE Controller")
        
        # UI Setup
        self.status_label = tk.Label(master, text="🔍 Click 'Connect' to start", fg="blue")
        self.status_label.pack(pady=5)
        
        self.connect_button = tk.Button(master, text="Connect", command=self.start_connection)
        self.connect_button.pack(pady=5)
        
        self.entry = tk.Entry(master, width=80)
        self.entry.pack(pady=5)
        self.entry.insert(0, "Enter command here")
        
        self.send_button = tk.Button(master, text="Send Command", command=self.send_command, state=tk.DISABLED)
        self.send_button.pack(pady=5)
        
        self.output = tk.Text(master, height=15, width=80)
        self.output.pack(pady=5)
        
        # BLE Setup
        self.client = None
        self.loop = asyncio.new_event_loop()
        self.connected = False
        self.ble_thread = None

    def start_connection(self):
        self.connect_button.config(state=tk.DISABLED)
        self.ble_thread = threading.Thread(target=self.run_ble_task, daemon=True)
        self.ble_thread.start()

    def run_ble_task(self):
        asyncio.set_event_loop(self.loop)
        self.loop.run_until_complete(self.connect_ble())

    async def connect_ble(self):
        self.log("⌛ Scanning for BLE devices...")
        self.set_status("🔍 Scanning...", "blue")
        
        try:
            device = await BleakScanner.find_device_by_name(DEVICE_NAME, timeout=15.0)
            
            if device is None:
                self.set_status("❌ Device not found", "red")
                self.log("Error: Could not find the ESP32 device")
                self.connect_button.config(state=tk.NORMAL)
                return
                
            self.log(f"Found device: {device.name} ({device.address})")
            self.set_status("🔗 Connecting...", "orange")
            
            self.client = BleakClient(device, loop=self.loop)
            await self.client.connect(timeout=20.0)
            
            # Verify characteristic exists
            services = self.client.services
            char_found = False
            for service in services:
                for char in service.characteristics:
                    if str(char.uuid).lower() == CHARACTERISTIC_UUID.lower():
                        char_found = True
                        break
            
            if not char_found:
                raise BleakError(f"Characteristic {CHARACTERISTIC_UUID} not found")
            
            self.set_status("✅ Connected", "green")
            self.connected = True
            self.send_button.config(state=tk.NORMAL)
            
            # Enable notifications
            await self.client.start_notify(CHARACTERISTIC_UUID, self.handle_notification)
            self.log("🔔 Notifications enabled - Ready to communicate")
            
        except Exception as e:
            self.set_status("❌ Connection failed", "red")
            self.log(f"Connection error: {str(e)}")
            if self.client:
                await self.client.disconnect()
            self.connect_button.config(state=tk.NORMAL)
            self.connected = False

    def send_command(self):
        data = self.entry.get().strip()
        if not data:
            self.log("⚠️ Empty command")
            return
            
        # Schedule the send operation on the BLE thread
        asyncio.run_coroutine_threadsafe(self.write_to_characteristic(data), self.loop)

    async def write_to_characteristic(self, data):
        try:
            if not self.connected or not self.client.is_connected:
                self.log("⚠️ Not connected to device")
                return
                
            self.log(f"📤 Sending: {data}")
            await self.client.write_gatt_char(
                CHARACTERISTIC_UUID, 
                data.encode('utf-8'),
                response=True
            )
            
        except Exception as e:
            self.log(f"⚠️ Write failed: {str(e)}")
            self.connected = False
            self.send_button.config(state=tk.DISABLED)

    def handle_notification(self, sender, data):
        try:
            msg = data.decode('utf-8')
            self.log(f"📨 Received: {msg}")
        except Exception as e:
            self.log(f"⚠️ Notification decode error: {str(e)}")

    def set_status(self, text, color):
        self.master.after(0, lambda: self.status_label.config(text=text, fg=color))

    def log(self, message):
        self.master.after(0, lambda: self.output.insert(tk.END, message + "\n"))
        self.master.after(0, lambda: self.output.see(tk.END))

    def on_closing(self):
        async def shutdown():
            if self.client and self.client.is_connected:
                try:
                    await self.client.stop_notify(CHARACTERISTIC_UUID)
                except:
                    pass
                await self.client.disconnect()
            self.loop.stop()
            
        if self.loop.is_running():
            asyncio.run_coroutine_threadsafe(shutdown(), self.loop)
        
        if self.ble_thread and self.ble_thread.is_alive():
            self.ble_thread.join(timeout=1)
            
        self.master.destroy()

if __name__ == "__main__":
    root = tk.Tk()
    app = BLEApp(root)
    root.protocol("WM_DELETE_WINDOW", app.on_closing)
    root.mainloop()