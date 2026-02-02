/**
 * API methods for retrieving tremor sessions.
 */
import api from './axios';

export const getSessions = () => api.get('/tracking/sessions/');
