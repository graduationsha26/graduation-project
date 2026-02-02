/**
 * API methods for device management.
 */
import api from './axios';

export const getDevices = () => api.get('/devices/');
