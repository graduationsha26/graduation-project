"""
MQTT Client for the Devices app.
Handles sensor data collection from IoT devices via MQTT and stores batches to BiometricData model.
Runs on a persistent thread to maintain connection and process incoming sensor readings.
"""
import paho.mqtt.client as mqtt
import json
import logging
import threading
from collections import deque
from datetime import datetime
import os
from dotenv import load_dotenv

# Import Django ORM models
from patients.models import BiometricData, Device

load_dotenv()

logger = logging.getLogger(__name__)

# Configuration
MQTT_BROKER = os.getenv('MQTT_BROKER', 'localhost')
MQTT_PORT = int(os.getenv('MQTT_PORT', 1883))
MQTT_TOPIC = 'tremo/sensors'
BATCH_SIZE = 50  # Batch size for sliding window prediction


class MQTTClient:
    """Persistent MQTT client for sensor data collection."""
    
    def __init__(self):
        self.client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION1)
        self.client.on_connect = self.on_connect
        self.client.on_message = self.on_message
        self.client.on_disconnect = self.on_disconnect
        
        # Batch buffer for sensor data
        self.data_buffer = deque(maxlen=BATCH_SIZE)
        self.buffer_lock = threading.Lock()
        self.connected = False
        self.running = True
    
    def on_connect(self, client, userdata, flags, rc):
        """Callback for MQTT connection."""
        if rc == 0:
            logger.info("MQTT client connected successfully")
            self.connected = True
            # Subscribe to sensor topic
            client.subscribe(MQTT_TOPIC)
            logger.info(f"Subscribed to topic: {MQTT_TOPIC}")
        else:
            logger.error(f"Failed to connect, return code {rc}")
            self.connected = False
    
    def on_disconnect(self, client, userdata, rc):
        """Callback for MQTT disconnection."""
        if rc != 0:
            logger.warning(f"Unexpected disconnection. Return code: {rc}")
        else:
            logger.info("Disconnected from MQTT broker")
        self.connected = False
    
    def on_message(self, client, userdata, msg):
        """
        Callback for MQTT message reception.
        Expects JSON payload with 9-axis sensor data.
        """
        try:
            payload = json.loads(msg.payload.decode())
            
            # Validate payload contains required fields
            required_fields = ['aX', 'aY', 'aZ', 'gX', 'gY', 'gZ', 'mX', 'mY', 'mZ', 'device_id']
            if not all(field in payload for field in required_fields):
                logger.warning(f"Payload missing required fields: {payload}")
                return
            
            # Add to buffer (thread-safe)
            with self.buffer_lock:
                self.data_buffer.append(payload)
            
            # When buffer is full, save batch to database
            if len(self.data_buffer) == BATCH_SIZE:
                self.save_batch()
        
        except json.JSONDecodeError:
            logger.error(f"Failed to decode JSON payload: {msg.payload}")
        except Exception as e:
            logger.error(f"Error processing message: {e}")
    
    def save_batch(self):
        """Save buffered sensor data to BiometricData model."""
        with self.buffer_lock:
            if len(self.data_buffer) == 0:
                return
            
            batch_data = list(self.data_buffer)
            self.data_buffer.clear()
        
        try:
            # Get device instance
            device_id = batch_data[0].get('device_id')
            device = Device.objects.get(device_id=device_id)
            
            # Create BiometricData records
            biometric_records = []
            for sensor_reading in batch_data:
                record = BiometricData(
                    device=device,
                    aX=float(sensor_reading['aX']),
                    aY=float(sensor_reading['aY']),
                    aZ=float(sensor_reading['aZ']),
                    gX=float(sensor_reading['gX']),
                    gY=float(sensor_reading['gY']),
                    gZ=float(sensor_reading['gZ']),
                    mX=float(sensor_reading['mX']),
                    mY=float(sensor_reading['mY']),
                    mZ=float(sensor_reading['mZ']),
                    result='normal',  # Will be updated by ML prediction
                    confidence=0.0
                )
                biometric_records.append(record)
            
            # Bulk create for performance
            BiometricData.objects.bulk_create(biometric_records)
            logger.info(f"Saved batch of {len(biometric_records)} records for device {device_id}")
        
        except Device.DoesNotExist:
            logger.error(f"Device not found: {device_id}")
        except Exception as e:
            logger.error(f"Error saving batch to database: {e}")
    
    def connect(self):
        """Connect to MQTT broker."""
        try:
            self.client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
            logger.info(f"Connecting to MQTT broker at {MQTT_BROKER}:{MQTT_PORT}")
        except Exception as e:
            logger.error(f"Failed to connect to MQTT broker: {e}")
    
    def start(self):
        """Start the MQTT client in a background thread."""
        try:
            self.connect()
            # Start network loop in background thread
            thread = threading.Thread(target=self.client.loop_forever, daemon=True)
            thread.start()
            logger.info("MQTT client started")
        except Exception as e:
            logger.error(f"Error starting MQTT client: {e}")
    
    def stop(self):
        """Stop the MQTT client."""
        self.running = False
        self.client.loop_stop()
        self.client.disconnect()
        logger.info("MQTT client stopped")
    
    def get_buffer(self):
        """Get current buffer data (for testing/debugging)."""
        with self.buffer_lock:
            return list(self.data_buffer)


# Global instance
mqtt_client = None


def get_mqtt_client():
    """Factory function to get or create MQTT client instance."""
    global mqtt_client
    if mqtt_client is None:
        mqtt_client = MQTTClient()
    return mqtt_client


def start_mqtt_service():
    """Initialize and start the MQTT service."""
    try:
        client = get_mqtt_client()
        client.start()
        return client
    except Exception as e:
        logger.error(f"Failed to start MQTT service: {e}")
        return None
