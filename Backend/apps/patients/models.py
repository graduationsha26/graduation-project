from django.db import models
from django.contrib.auth.models import User


class Patient(models.Model):
    """Patient profile model."""
    user = models.OneToOneField(User, on_delete=models.CASCADE)
    date_of_birth = models.DateField(null=True, blank=True)
    medical_condition = models.CharField(max_length=255, blank=True)
    created_at = models.DateTimeField(auto_now_add=True)
    updated_at = models.DateTimeField(auto_now=True)

    def __str__(self):
        return f"{self.user.first_name} {self.user.last_name}"


class Device(models.Model):
    """Device model for tracking hardware."""
    patient = models.ForeignKey(Patient, on_delete=models.CASCADE, related_name='devices')
    device_id = models.CharField(max_length=100, unique=True)
    device_name = models.CharField(max_length=255)
    is_active = models.BooleanField(default=True)
    created_at = models.DateTimeField(auto_now_add=True)
    updated_at = models.DateTimeField(auto_now=True)

    def __str__(self):
        return self.device_name


class BiometricData(models.Model):
    """
    Biometric data model storing 9-axis sensor readings (accelerometer, gyroscope, magnetometer).
    Each record represents a single sensor sample from the IMU.
    """
    device = models.ForeignKey(Device, on_delete=models.CASCADE, related_name='biometric_data')
    
    # Accelerometer axes (aX, aY, aZ)
    aX = models.FloatField()
    aY = models.FloatField()
    aZ = models.FloatField()
    
    # Gyroscope axes (gX, gY, gZ)
    gX = models.FloatField()
    gY = models.FloatField()
    gZ = models.FloatField()
    
    # Magnetometer axes (mX, mY, mZ)
    mX = models.FloatField()
    mY = models.FloatField()
    mZ = models.FloatField()
    
    # Tremor detection result
    result = models.CharField(
        max_length=50,
        choices=[
            ('normal', 'Normal'),
            ('tremor', 'Tremor Detected'),
            ('severe_tremor', 'Severe Tremor'),
        ],
        default='normal'
    )
    
    # Confidence score (0-1) for the prediction
    confidence = models.FloatField(default=0.0)
    
    # Timestamp for data collection
    timestamp = models.DateTimeField(auto_now_add=True)
    
    class Meta:
        ordering = ['-timestamp']
        indexes = [
            models.Index(fields=['device', '-timestamp']),
        ]

    def __str__(self):
        return f"{self.device.device_name} - {self.result} at {self.timestamp}"
