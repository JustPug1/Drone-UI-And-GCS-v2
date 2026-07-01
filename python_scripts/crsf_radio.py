import serial # type: ignore
import threading
import time

class CRSF_Radio:
    def __init__(self, port='COM7', baud_rate=420000, connection_timeout=60):
        self.serial_lock = threading.Lock()
        
        # --- Telemetry Data Cache ---
        self.battery_voltage = 0.0
        self.flight_mode = "UNKNOWN"
        self.pitch = 0.0      # Radians
        self.roll = 0.0       # Radians
        self.yaw = 0.0        # Radians
        self.altitude = 0.0   # Meters
        
        self.telemetry_running = True
        self.ser = None

        # --- Connection Logic ---
        start_time = time.time()
        print(f"[PYTHON] Searching for {port} (Timeout: {connection_timeout}s)...")
        
        while time.time() - start_time < connection_timeout:
            try:
                # Attempt to open the serial port
                self.ser = serial.Serial(port, baud_rate, timeout=0.1)
                print(f"[PYTHON] Connected to {port} successfully.")
                break 
            except (serial.SerialException, FileNotFoundError):
                # Port not found or busy, wait a moment before retrying
                time.sleep(1)
        
        # If the loop finishes and self.ser is still None, we timed out
        if self.ser is None or not self.ser.is_open:
            raise TimeoutError(f"Failed to connect to {port} within {connection_timeout} seconds. Check your connection.")
        # -------------------------

        # Start the background telemetry listener
        self.rx_thread = threading.Thread(target=self._telemetry_loop, daemon=True)
        self.rx_thread.start()
        print(f"[PYTHON] CRSF Radio Initialized. Telemetry thread active.")

    def _crc8_dvb_s2(self, data):
        crc = 0
        for byte in data:
            crc ^= byte
            for _ in range(8):
                if crc & 0x80:
                    crc = ((crc << 1) ^ 0xD5) & 0xFF
                else:
                    crc = (crc << 1) & 0xFF
        return crc

    def _telemetry_loop(self):
        """Background thread that constantly reads RXD for telemetry."""
        while self.telemetry_running:
            try:
                # CRSF packets always start with Sync Byte 0xC8
                if self.ser.read(1) == b'\xC8':
                    length_byte = self.ser.read(1)
                    if not length_byte: continue
                    length = length_byte[0]
                    
                    # Read the rest of the packet based on length
                    payload_and_crc = self.ser.read(length)
                    if len(payload_and_crc) != length: continue
                    
                    frame_type = payload_and_crc[0]
                    payload = payload_and_crc[1:-1]
                    
                    # 1. Parse Battery Sensor (Type 0x08)
                    if frame_type == 0x08 and len(payload) >= 2:
                        volt_raw = (payload[0] << 8) | payload[1]
                        self.battery_voltage = volt_raw / 10.0
                        
                    # 2. Parse Flight Mode (Type 0x21)
                    elif frame_type == 0x21:
                        self.flight_mode = payload.decode('ascii', errors='ignore').strip('\x00')
                        
                    # 3. Parse Attitude: Pitch, Roll, Yaw (Type 0x1E)
                    elif frame_type == 0x1E and len(payload) >= 6:
                        # 16-bit signed integers, Big-Endian (Radians * 10000)
                        pitch_raw = int.from_bytes(payload[0:2], byteorder='big', signed=True)
                        roll_raw = int.from_bytes(payload[2:4], byteorder='big', signed=True)
                        yaw_raw = int.from_bytes(payload[4:6], byteorder='big', signed=True)
                        
                        self.pitch = pitch_raw / 10000.0
                        self.roll = roll_raw / 10000.0
                        self.yaw = yaw_raw / 10000.0

                    # 4. Parse GPS / Altitude (Type 0x02)
                    elif frame_type == 0x02 and len(payload) >= 15:
                        # Altitude is packed into bytes 12 and 13 (Big-Endian)
                        # CRSF Altitude is offset by +1000m to prevent negative numbers
                        alt_raw = (payload[12] << 8) | payload[13]
                        self.altitude = alt_raw - 1000.0
                        
            except Exception as e:
                pass # Silently handle serial read timeouts

    def get_telemetry(self):
        """C++ calls this to update the UI."""
        return {
            "voltage": self.battery_voltage, 
            "mode": self.flight_mode,
            "pitch": self.pitch,
            "roll": self.roll,
            "yaw": self.yaw,
            "altitude": self.altitude
        }

    def update_rc(self, roll, pitch, throttle, yaw, aux1_arm):
        """
        C++ calls this at ~150Hz with PWM values (1000-2000).
        AETR Mapping: Roll=0, Pitch=1, Throttle=2, Yaw=3, Aux1=4
        """
        channels_pwm = [roll, pitch, throttle, yaw, aux1_arm, 1000, 1000, 1000]
        
        ch_crsf = []
        for pwm in channels_pwm:
            val = int((pwm - 1500) * 1.639 + 992)
            val = max(0, min(1984, val))
            ch_crsf.append(val)
            
        while len(ch_crsf) < 16: ch_crsf.append(992)

        bits = 0
        bit_len = 0
        payload = bytearray()
        for val in ch_crsf:
            bits |= (val & 0x7FF) << bit_len
            bit_len += 11
            while bit_len >= 8:
                payload.append(bits & 0xFF)
                bits >>= 8
                bit_len -= 8
                
        crc_data = bytearray([0x16]) + payload
        crc = self._crc8_dvb_s2(crc_data)
        packet = bytearray([0xC8, 24]) + crc_data + bytearray([crc])
        
        with self.serial_lock:
            self.ser.write(packet) # type: ignore
            print(f"[PYTHON] {packet}")

    def close(self):
        self.telemetry_running = False
        if self.ser and self.ser.is_open:
            self.ser.close()