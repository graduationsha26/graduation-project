/**
 * API methods for managing patients.
 */
import api from './axios';

export const getPatients = () => api.get('/patients/');
export const getPatient = (id) => api.get(`/patients/${id}/`);
