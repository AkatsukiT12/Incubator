from flask import Flask, jsonify
from flask_cors import CORS
import serial
import json
import threading
import time

app = Flask(__name__)
CORS(app)  # Enable CORS for Flutter app to access the API

# Configuration
ARDUINO_PORT = 'COM7'  # Change this to your Arduino port (COM3, COM4 on Windows, /dev/ttyUSB0, /dev/ttyACM0 on Linux/Mac)
BAUD_RATE = 9600

# Global variable to store the latest sensor data
latest_data = {
    'temperature': 0.0,
    'humidity': 0.0,
    'heartRate': 0,
    'skinColor': '#FFFFFF',
    'oxygenLevel': 0.0,
    'co2Level': 0.0,
    'soundLevel': 0.0,
    'timestamp': time.time()
}

# Serial connection
ser = None


def init_serial():
    """Initialize serial connection to Arduino"""
    global ser
    try:
        ser = serial.Serial(ARDUINO_PORT, BAUD_RATE, timeout=1)
        time.sleep(2)  # Wait for Arduino to reset
        print(f"✓ Connected to Arduino on {ARDUINO_PORT}")
        return True
    except serial.SerialException as e:
        print(f"✗ Failed to connect to Arduino: {e}")
        print(f"  Make sure Arduino is connected to {ARDUINO_PORT}")
        return False


def read_arduino_data():
    """Continuously read data from Arduino in a separate thread"""
    global latest_data, ser

    while True:
        try:
            if ser and ser.in_waiting > 0:
                # Read line from Arduino
                line = ser.readline().decode('utf-8').strip()

                if line:
                    try:
                        # Parse JSON data from Arduino
                        data = json.loads(line)

                        # Update latest_data with new readings
                        latest_data.update({
                            'temperature': float(data.get('temperature', 0)),
                            'humidity': float(data.get('humidity', 0)),
                            'heartRate': int(data.get('heartRate', 0)),
                            'skinColor': data.get('skinColor', '#FFFFFF'),
                            'oxygenLevel': float(data.get('oxygenLevel', 0)),
                            'co2Level': float(data.get('co2Level', 0)),
                            'soundLevel': float(data.get('soundLevel', 0)),
                            'timestamp': time.time()
                        })

                        print(
                            f"✓ Data received: Temp={latest_data['temperature']}°C, HR={latest_data['heartRate']} BPM")

                    except json.JSONDecodeError:
                        print(f"✗ Invalid JSON from Arduino: {line}")

        except serial.SerialException as e:
            print(f"✗ Serial connection error: {e}")
            print("  Attempting to reconnect...")
            time.sleep(5)
            init_serial()

        except Exception as e:
            print(f"✗ Unexpected error: {e}")

        time.sleep(0.1)  # Small delay to prevent CPU overload


@app.route('/api/data', methods=['GET'])
def get_data():
    """API endpoint to send data to Flutter app"""
    return jsonify(latest_data)


@app.route('/api/status', methods=['GET'])
def get_status():
    """Check server and Arduino connection status"""
    is_connected = ser is not None and ser.is_open
    age = time.time() - latest_data['timestamp']

    return jsonify({
        'server_running': True,
        'arduino_connected': is_connected,
        'last_update_seconds_ago': round(age, 2),
        'port': ARDUINO_PORT
    })


@app.route('/', methods=['GET'])
def home():
    """Home page with basic info"""
    return '''
    <html>
        <head>
            <title>Incubator Monitor Server</title>
            <style>
                body {
                    font-family: Arial, sans-serif;
                    max-width: 800px;
                    margin: 50px auto;
                    padding: 20px;
                    background: #0A0E21;
                    color: white;
                }
                .card {
                    background: #1D1E33;
                    padding: 20px;
                    border-radius: 10px;
                    margin: 20px 0;
                }
                .success { color: #4CAF50; }
                .error { color: #f44336; }
                code {
                    background: #111;
                    padding: 2px 6px;
                    border-radius: 3px;
                }
            </style>
        </head>
        <body>
            <h1>🏥 Incubator Monitor Server</h1>
            <div class="card">
                <h2>Server Status</h2>
                <p class="success">✓ Server is running</p>
                <p>API Endpoint: <code>/api/data</code></p>
                <p>Status Check: <code>/api/status</code></p>
            </div>
            <div class="card">
                <h2>Setup Instructions</h2>
                <ol>
                    <li>Connect Arduino to your computer</li>
                    <li>Update ARDUINO_PORT in server.py to match your port</li>
                    <li>Upload the Arduino sketch to your board</li>
                    <li>Restart this server</li>
                    <li>Update Flutter app with this server's IP address</li>
                </ol>
            </div>
            <div class="card">
                <h2>Find Your IP Address</h2>
                <p><strong>Windows:</strong> <code>ipconfig</code></p>
                <p><strong>Mac/Linux:</strong> <code>ifconfig</code> or <code>ip addr</code></p>
                <p>Use this IP in your Flutter app's serverUrl</p>
            </div>
        </body>
    </html>
    '''


def main():
    """Main function to start the server"""
    print("=" * 50)
    print("  Incubator Monitor Server")
    print("=" * 50)

    # Initialize serial connection
    if init_serial():
        # Start Arduino reading thread
        arduino_thread = threading.Thread(target=read_arduino_data, daemon=True)
        arduino_thread.start()
        print("✓ Arduino data reader thread started")
    else:
        print("⚠ Server starting without Arduino connection")
        print("  Data will be available once Arduino is connected")

    # Get local IP address
    import socket
    hostname = socket.gethostname()
    local_ip = socket.gethostbyname(hostname)

    print("\n" + "=" * 50)
    print(f"  Server running on: http://{local_ip}:5000")
    print(f"  API endpoint: http://{local_ip}:5000/api/data")
    print("  Use this IP in your Flutter app!")
    print("=" * 50 + "\n")

    # Start Flask server
    app.run(host='0.0.0.0', port=5000, debug=False)


if __name__ == '__main__':
    main()