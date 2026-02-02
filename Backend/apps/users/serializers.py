"""
Serializers for the Users app.
Handles conversion between User models and JSON.
"""
from rest_framework import serializers
from .models import User  # Assuming User model exists or will exist

# class UserSerializer(serializers.ModelSerializer):
#     class Meta:
#         model = User
#         fields = '__all__'
