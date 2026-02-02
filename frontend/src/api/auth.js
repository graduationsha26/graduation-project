/**
 * API methods for authentication (login, logout, register).
 */
import api from './axios';

export const login = (credentials) => api.post('/auth/login/', credentials);
export const logout = () => api.post('/auth/logout/');
