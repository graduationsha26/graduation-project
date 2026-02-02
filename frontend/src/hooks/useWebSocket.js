/**
 * Custom hook for WebSocket connections.
 * Manages persistent connection to Django Channels WebSocket consumer.
 * Handles connection lifecycle, message processing, and auto-reconnection.
 */
import { useEffect, useRef, useCallback, useState } from 'react';

const useWebSocket = (url, onMessage, onError, onConnect, onDisconnect) => {
    const wsRef = useRef(null);
    const reconnectTimeoutRef = useRef(null);
    const [isConnected, setIsConnected] = useState(false);
    const [lastMessage, setLastMessage] = useState(null);
    const reconnectAttemptsRef = useRef(0);
    const MAX_RECONNECT_ATTEMPTS = 5;
    const RECONNECT_DELAY = 3000; // milliseconds

    /**
     * Send a message through the WebSocket.
     */
    const send = useCallback((data) => {
        if (wsRef.current && wsRef.current.readyState === WebSocket.OPEN) {
            wsRef.current.send(JSON.stringify(data));
        } else {
            console.warn('WebSocket is not connected');
            if (onError) {
                onError(new Error('WebSocket not connected'));
            }
        }
    }, [onError]);

    /**
     * Send a ping message to keep connection alive.
     */
    const ping = useCallback(() => {
        send({ type: 'ping' });
    }, [send]);

    /**
     * Connect to WebSocket server.
     */
    const connect = useCallback(() => {
        if (wsRef.current) {
            return; // Already connected or connecting
        }

        try {
            const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
            const wsUrl = `${protocol}//${window.location.host}${url}`;
            
            wsRef.current = new WebSocket(wsUrl);

            wsRef.current.onopen = () => {
                console.log('WebSocket connected');
                setIsConnected(true);
                reconnectAttemptsRef.current = 0;
                
                if (onConnect) {
                    onConnect();
                }

                // Set up keep-alive ping
                const pingInterval = setInterval(() => {
                    if (wsRef.current && wsRef.current.readyState === WebSocket.OPEN) {
                        ping();
                    } else {
                        clearInterval(pingInterval);
                    }
                }, 30000); // Ping every 30 seconds
            };

            wsRef.current.onmessage = (event) => {
                try {
                    const message = JSON.parse(event.data);
                    setLastMessage(message);

                    if (onMessage) {
                        onMessage(message);
                    }
                } catch (err) {
                    console.error('Failed to parse WebSocket message:', err);
                    if (onError) {
                        onError(err);
                    }
                }
            };

            wsRef.current.onerror = (event) => {
                console.error('WebSocket error:', event);
                setIsConnected(false);
                
                if (onError) {
                    onError(new Error('WebSocket error'));
                }
            };

            wsRef.current.onclose = () => {
                console.log('WebSocket disconnected');
                setIsConnected(false);
                wsRef.current = null;

                if (onDisconnect) {
                    onDisconnect();
                }

                // Attempt to reconnect
                if (reconnectAttemptsRef.current < MAX_RECONNECT_ATTEMPTS) {
                    reconnectTimeoutRef.current = setTimeout(() => {
                        console.log(`Reconnecting... Attempt ${reconnectAttemptsRef.current + 1}`);
                        reconnectAttemptsRef.current += 1;
                        connect();
                    }, RECONNECT_DELAY);
                } else {
                    console.error('Max reconnection attempts reached');
                }
            };
        } catch (error) {
            console.error('Failed to create WebSocket connection:', error);
            if (onError) {
                onError(error);
            }
        }
    }, [url, onMessage, onError, onConnect, onDisconnect, ping]);

    /**
     * Disconnect from WebSocket.
     */
    const disconnect = useCallback(() => {
        if (reconnectTimeoutRef.current) {
            clearTimeout(reconnectTimeoutRef.current);
        }

        if (wsRef.current) {
            wsRef.current.close();
            wsRef.current = null;
        }

        setIsConnected(false);
    }, []);

    // Connect on mount, disconnect on unmount
    useEffect(() => {
        connect();

        return () => {
            disconnect();
        };
    }, [connect, disconnect]);

    return {
        isConnected,
        send,
        ping,
        lastMessage,
        disconnect,
        connect
    };
};

export default useWebSocket;
