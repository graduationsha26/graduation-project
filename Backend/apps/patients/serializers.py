"""
Serializers for the Patients app.
Handles serialization of Patient data.
"""
from rest_framework import serializers
from .models import Patient  # Assuming Patient model exists

# class PatientSerializer(serializers.ModelSerializer):
#     class Meta:
#         model = Patient
#         fields = '__all__'
