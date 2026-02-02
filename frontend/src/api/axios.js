/**
 * Configured Axios instance for API requests.
 * Includes base URL and default headers.
 */
import axios from 'axios';

const api = axios.create({
    baseURL: import.meta.env.VITE_API_URL,
    headers: {
        'Content-Type': 'application/json',
    },
});

export default api;
