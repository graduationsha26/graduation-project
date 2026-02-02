"""
Prediction logic for Machine Learning models.
Implements a sliding window service that loads the Random Forest model and predicts tremor status.
Uses a 50-sample window to classify tremor detection and severity based on 9-axis sensor data.
"""
import numpy as np
from collections import deque
import logging
import os
import pickle
from pathlib import Path
import json

logger = logging.getLogger(__name__)

# Model paths
MODEL_DIR = Path(__file__).resolve().parent / 'models'
RF_MODEL_PATH = MODEL_DIR / 'random_forest_model.pkl'


class TremorPredictor:
    """
    Sliding window tremor detection service.
    Uses Random Forest model trained on 9-axis sensor data to detect and classify tremor severity.
    """
    
    WINDOW_SIZE = 50  # Number of samples for feature extraction
    FREQUENCY_BANDS = {
        'parkinsons': (3, 8),  # Hz - Parkinsonian tremor frequency range
        'essential': (4, 12),   # Hz - Essential tremor frequency range
    }
    
    def __init__(self, model_path=None):
        """
        Initialize the predictor with trained Random Forest model.
        
        Args:
            model_path: Path to trained RF model. If None, uses default path.
        """
        self.window_size = self.WINDOW_SIZE
        self.window = deque(maxlen=self.window_size)
        self.model = None
        self.scaler = None
        self.feature_names = None
        
        # Try to load model
        model_file = model_path or RF_MODEL_PATH
        if os.path.exists(model_file):
            self.load_model(model_file)
        else:
            logger.warning(f"Model file not found at {model_file}. Using dummy model for development.")
            self._create_dummy_model()
    
    def load_model(self, model_path):
        """
        Load pre-trained Random Forest model from disk.
        """
        try:
            with open(model_path, 'rb') as f:
                model_data = pickle.load(f)
                self.model = model_data.get('model')
                self.scaler = model_data.get('scaler')
                self.feature_names = model_data.get('feature_names')
            logger.info(f"Model loaded successfully from {model_path}")
        except Exception as e:
            logger.error(f"Failed to load model from {model_path}: {e}")
            self._create_dummy_model()
    
    def _create_dummy_model(self):
        """
        Create a dummy model for development/testing.
        In production, a real trained model should be provided.
        """
        logger.warning("Creating dummy model for development")
        self.model = None
        self.scaler = None
        self.feature_names = [
            'aX_rms', 'aY_rms', 'aZ_rms',
            'gX_rms', 'gY_rms', 'gZ_rms',
            'mX_rms', 'mY_rms', 'mZ_rms',
            'aX_mean', 'aY_mean', 'aZ_mean',
            'gX_mean', 'gY_mean', 'gZ_mean',
            'mX_mean', 'mY_mean', 'mZ_mean',
            'aX_std', 'aY_std', 'aZ_std',
            'gX_std', 'gY_std', 'gZ_std',
            'mX_std', 'mY_std', 'mZ_std',
            'dominant_frequency', 'frequency_power'
        ]
    
    def extract_features(self, readings):
        """
        Extract statistical and frequency-domain features from sensor window.
        
        Args:
            readings: List of sensor dictionaries with 9-axis data
            
        Returns:
            numpy array of shape (n_features,) with extracted features
        """
        if len(readings) < self.window_size:
            return None
        
        # Convert readings to numpy arrays
        aX = np.array([r['aX'] for r in readings])
        aY = np.array([r['aY'] for r in readings])
        aZ = np.array([r['aZ'] for r in readings])
        gX = np.array([r['gX'] for r in readings])
        gY = np.array([r['gY'] for r in readings])
        gZ = np.array([r['gZ'] for r in readings])
        mX = np.array([r['mX'] for r in readings])
        mY = np.array([r['mY'] for r in readings])
        mZ = np.array([r['mZ'] for r in readings])
        
        features = []
        
        # RMS (Root Mean Square) features - energy in signal
        for axis_data in [aX, aY, aZ, gX, gY, gZ, mX, mY, mZ]:
            features.append(np.sqrt(np.mean(axis_data ** 2)))
        
        # Mean features
        for axis_data in [aX, aY, aZ, gX, gY, gZ, mX, mY, mZ]:
            features.append(np.mean(axis_data))
        
        # Standard deviation features - signal variability
        for axis_data in [aX, aY, aZ, gX, gY, gZ, mX, mY, mZ]:
            features.append(np.std(axis_data))
        
        # Frequency-domain features using FFT (Fast Fourier Transform)
        # Combine acceleration axes for frequency analysis
        combined_accel = np.sqrt(aX**2 + aY**2 + aZ**2)
        
        # Compute FFT
        fft_result = np.fft.fft(combined_accel)
        frequencies = np.fft.fftfreq(len(combined_accel))
        power_spectrum = np.abs(fft_result) ** 2
        
        # Find dominant frequency (in 3-8 Hz range for Parkinsons)
        valid_idx = (frequencies > 0.05) & (frequencies < 0.15)  # Normalized freq range
        if np.any(valid_idx):
            dominant_freq_idx = np.argmax(power_spectrum[valid_idx])
            dominant_freq = frequencies[valid_idx][dominant_freq_idx]
        else:
            dominant_freq = 0.0
        
        features.append(dominant_freq)
        
        # Total power in tremor frequency band
        tremor_power = np.sum(power_spectrum[valid_idx]) if np.any(valid_idx) else 0.0
        features.append(tremor_power)
        
        return np.array(features, dtype=np.float32)
    
    def predict(self, readings):
        """
        Predict tremor status from sensor readings using sliding window.
        
        Args:
            readings: List of sensor data dictionaries (minimum WINDOW_SIZE)
            
        Returns:
            Dictionary with prediction results
        """
        try:
            # Ensure readings is at least window size
            if len(readings) < self.window_size:
                # Pad with zeros if not enough data
                readings = readings + [
                    {k: 0.0 for k in readings[0].keys()}
                    for _ in range(self.window_size - len(readings))
                ]
            
            # Extract features from sliding window
            features = self.extract_features(readings[-self.window_size:])
            
            if features is None:
                return self._dummy_prediction('normal', 0.0)
            
            # Normalize features if scaler exists
            if self.scaler is not None:
                features = self.scaler.transform(features.reshape(1, -1)).flatten()
            else:
                # Simple normalization if no scaler available
                features = (features - np.mean(features)) / (np.std(features) + 1e-7)
            
            # Run prediction
            if self.model is not None:
                prediction = self.model.predict(features.reshape(1, -1))[0]
                probabilities = self.model.predict_proba(features.reshape(1, -1))[0]
                confidence = np.max(probabilities)
            else:
                # Dummy prediction based on gZ RMS (simple heuristic)
                gZ_rms = features[5]  # gZ RMS is at index 5
                if gZ_rms > 0.7:
                    prediction = 'severe_tremor'
                    confidence = 0.85
                elif gZ_rms > 0.4:
                    prediction = 'tremor'
                    confidence = 0.75
                else:
                    prediction = 'normal'
                    confidence = 0.9
            
            # Calculate amplitude from acceleration data
            aZ_values = np.array([r['aZ'] for r in readings[-self.window_size:]])
            amplitude = np.max(np.abs(aZ_values))
            
            # Calculate frequency estimate
            frequency = features[-2]  # Dominant frequency is second to last
            
            return {
                'result': prediction,
                'confidence': float(confidence),
                'amplitude': float(amplitude),
                'frequency': float(frequency),
                'timestamp': self._get_timestamp()
            }
        
        except Exception as e:
            logger.error(f"Prediction error: {e}")
            return self._dummy_prediction('error', 0.0)
    
    def _dummy_prediction(self, result, confidence):
        """Return a dummy prediction result."""
        return {
            'result': result,
            'confidence': confidence,
            'amplitude': 0.0,
            'frequency': 0.0,
            'timestamp': self._get_timestamp()
        }
    
    def _get_timestamp(self):
        """Get current timestamp in ISO format."""
        from datetime import datetime
        return datetime.utcnow().isoformat()
    
    def update_window(self, sensor_data):
        """
        Add new sensor reading to the sliding window.
        
        Args:
            sensor_data: Dictionary with 9-axis sensor values
        """
        self.window.append(sensor_data)
    
    def get_window_data(self):
        """Get current window data."""
        return list(self.window)
    
    def is_window_ready(self):
        """Check if window has enough data for prediction."""
        return len(self.window) >= self.window_size


# Global predictor instance
_predictor_instance = None


def get_predictor():
    """Factory function to get or create the predictor instance."""
    global _predictor_instance
    if _predictor_instance is None:
        _predictor_instance = TremorPredictor()
    return _predictor_instance


def predict_from_batch(readings):
    """
    Convenience function to run prediction on a batch of readings.
    
    Args:
        readings: List of sensor data dictionaries
        
    Returns:
        Prediction result dictionary
    """
    predictor = get_predictor()
    return predictor.predict(readings)
