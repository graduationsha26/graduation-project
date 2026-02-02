"""
WebSocket consumers for real-time tracking.
Handles incoming websocket connections and broadcasts tremor detection results from MQTT thread.
Uses async consumers for high-performance real-time data streaming.
"""
from channels.generic.websocket import AsyncWebsocketConsumer
from channels.layers import get_channel_layer
import json
import logging
import asyncio
from asgiref.sync import sync_to_async

# Import ML prediction service
from ml.predict import TremorPredictor

logger = logging.getLogger(__name__)


class TremorConsumer(AsyncWebsocketConsumer):
    """
    WebSocket consumer for real-time tremor data streaming.
    Receives sensor data from MQTT, runs ML predictions, and broadcasts results to connected clients.
    """
    
    async def connect(self):
        """
        Handle WebSocket connection.
        Join user to a group for broadcasting.
        """
        self.user_id = self.scope['url_route']['kwargs'].get('user_id', 'global')
        self.room_group_name = f'tremor_{self.user_id}'
        
        # Join the group
        await self.channel_layer.group_add(
            self.room_group_name,
            self.channel_name
        )
        
        await self.accept()
        logger.info(f"WebSocket connection established for user: {self.user_id}")
        
        # Send connection confirmation
        await self.send(text_data=json.dumps({
            'type': 'connection_established',
            'message': f'Connected to tremor tracking for user {self.user_id}'
        }))
    
    async def disconnect(self, close_code):
        """
        Handle WebSocket disconnection.
        Remove user from broadcast group.
        """
        await self.channel_layer.group_discard(
            self.room_group_name,
            self.channel_name
        )
        logger.info(f"WebSocket disconnected for user: {self.user_id}, code: {close_code}")
    
    async def receive(self, text_data):
        """
        Receive sensor data from client and process it.
        Expected format:
        {
            'type': 'sensor_data',
            'data': {
                'device_id': 'device_001',
                'readings': [{aX, aY, aZ, gX, gY, gZ, mX, mY, mZ}, ...]
            }
        }
        """
        try:
            message = json.loads(text_data)
            message_type = message.get('type')
            
            if message_type == 'sensor_data':
                await self.handle_sensor_data(message.get('data', {}))
            elif message_type == 'ping':
                # Simple keep-alive message
                await self.send(text_data=json.dumps({'type': 'pong'}))
        
        except json.JSONDecodeError:
            logger.error(f"Invalid JSON received: {text_data}")
            await self.send(text_data=json.dumps({
                'type': 'error',
                'message': 'Invalid JSON format'
            }))
        except Exception as e:
            logger.error(f"Error processing received data: {e}")
            await self.send(text_data=json.dumps({
                'type': 'error',
                'message': str(e)
            }))
    
    async def handle_sensor_data(self, data):
        """
        Process sensor data and run ML prediction.
        """
        try:
            device_id = data.get('device_id')
            readings = data.get('readings', [])
            
            if not device_id or not readings:
                logger.warning("Incomplete sensor data received")
                return
            
            # Run prediction asynchronously
            prediction_result = await self.predict_tremor(readings)
            
            # Broadcast result to all connected clients in the group
            await self.channel_layer.group_send(
                self.room_group_name,
                {
                    'type': 'tremor_prediction',
                    'device_id': device_id,
                    'result': prediction_result['result'],
                    'confidence': prediction_result['confidence'],
                    'amplitude': prediction_result.get('amplitude', 0.0),
                    'frequency': prediction_result.get('frequency', 0.0),
                    'timestamp': prediction_result.get('timestamp')
                }
            )
        except Exception as e:
            logger.error(f"Error handling sensor data: {e}")
    
    async def tremor_prediction(self, event):
        """
        Broadcast handler for tremor prediction results.
        Called when group_send is triggered.
        """
        await self.send(text_data=json.dumps({
            'type': 'tremor_update',
            'device_id': event['device_id'],
            'result': event['result'],
            'confidence': event['confidence'],
            'amplitude': event['amplitude'],
            'frequency': event['frequency'],
            'timestamp': event['timestamp']
        }))
    
    async def predict_tremor(self, readings):
        """
        Run ML prediction on sensor readings.
        Uses a sliding window approach.
        """
        try:
            # Initialize predictor
            predictor = TremorPredictor()
            
            # Predict tremor status
            result = await sync_to_async(predictor.predict)(readings)
            
            return result
        except Exception as e:
            logger.error(f"Prediction error: {e}")
            return {
                'result': 'error',
                'confidence': 0.0,
                'amplitude': 0.0,
                'frequency': 0.0,
                'timestamp': None
            }


class NotificationConsumer(AsyncWebsocketConsumer):
    """
    WebSocket consumer for general notifications.
    Can be extended for alerts, status updates, etc.
    """
    
    async def connect(self):
        """Handle connection to notification channel."""
        self.room_group_name = 'notifications_global'
        
        await self.channel_layer.group_add(
            self.room_group_name,
            self.channel_name
        )
        
        await self.accept()
        logger.info("Notification consumer connected")
    
    async def disconnect(self, close_code):
        """Handle disconnection from notification channel."""
        await self.channel_layer.group_discard(
            self.room_group_name,
            self.channel_name
        )
    
    async def send_notification(self, event):
        """Send notification to client."""
        await self.send(text_data=json.dumps({
            'type': 'notification',
            'message': event['message'],
            'level': event.get('level', 'info'),
            'timestamp': event.get('timestamp')
        }))
