/**
 * Custom hook for authentication logic.
 * Manages user state and login/logout functions.
 */
import { useState } from 'react';

const useAuth = () => {
    const [user, setUser] = useState(null);
    return { user };
};

export default useAuth;
