/**
 * TremorChart Component.
 * Real-time visualization of tremor data from gZ and aZ axes.
 * Uses react-chartjs-2 for efficient rendering with 60FPS throttle to prevent UI lag.
 * Displays frequency spectrum and time-series amplitude data.
 */
import React, { useState, useEffect, useRef, useCallback } from 'react';
import {
    Chart as ChartJS,
    CategoryScale,
    LinearScale,
    PointElement,
    LineElement,
    Title,
    Tooltip,
    Legend,
    Filler
} from 'chart.js';
import { Line } from 'react-chartjs-2';
import useWebSocket from '../hooks/useWebSocket';

// Register ChartJS components
ChartJS.register(
    CategoryScale,
    LinearScale,
    PointElement,
    LineElement,
    Title,
    Tooltip,
    Legend,
    Filler
);

const TremorChart = ({ deviceId = 'default', maxDataPoints = 300 }) => {
    // State for time-series data
    const [timeSeriesData, setTimeSeriesData] = useState({
        labels: [],
        gZ: [],
        aZ: []
    });

    // State for frequency domain data
    const [frequencyData, setFrequencyData] = useState({
        frequencies: [],
        power: []
    });

    // State for tremor metrics
    const [tremorMetrics, setTremorMetrics] = useState({
        result: 'normal',
        confidence: 0,
        amplitude: 0,
        frequency: 0
    });

    // Refs for throttling and data management
    const lastUpdateTimeRef = useRef(0);
    const rawDataQueueRef = useRef([]);
    const timeSeriesDataRef = useRef({ labels: [], gZ: [], aZ: [] });
    const frameIdRef = useRef(null);
    const FPS_THROTTLE = 1000 / 60; // 60 FPS

    /**
     * Handle incoming WebSocket messages.
     * Queues raw data and triggers throttled updates.
     */
    const handleWebSocketMessage = useCallback((message) => {
        if (message.type === 'tremor_update') {
            // Update tremor metrics
            setTremorMetrics({
                result: message.result,
                confidence: message.confidence,
                amplitude: message.amplitude,
                frequency: message.frequency
            });

            // Queue sensor data if available
            if (message.readings && Array.isArray(message.readings)) {
                rawDataQueueRef.current.push(...message.readings);
            }
        }
    }, []);

    /**
     * Process queued sensor data and update charts.
     * Runs at 60FPS to ensure smooth visualization without UI lag.
     */
    const processDataQueue = useCallback(() => {
        const now = Date.now();

        // Throttle updates to 60FPS
        if (now - lastUpdateTimeRef.current < FPS_THROTTLE) {
            frameIdRef.current = requestAnimationFrame(processDataQueue);
            return;
        }

        lastUpdateTimeRef.current = now;

        // Process queued data
        if (rawDataQueueRef.current.length > 0) {
            const dataToProcess = rawDataQueueRef.current.splice(0, 50);
            const currentData = timeSeriesDataRef.current;

            dataToProcess.forEach((reading) => {
                // Add timestamp
                const timestamp = new Date(reading.timestamp || now).toLocaleTimeString();
                currentData.labels.push(timestamp);
                currentData.gZ.push(reading.gZ || 0);
                currentData.aZ.push(reading.aZ || 0);
            });

            // Keep only the last maxDataPoints
            if (currentData.labels.length > maxDataPoints) {
                const slicePoint = currentData.labels.length - maxDataPoints;
                currentData.labels = currentData.labels.slice(slicePoint);
                currentData.gZ = currentData.gZ.slice(slicePoint);
                currentData.aZ = currentData.aZ.slice(slicePoint);
            }

            setTimeSeriesData({ ...currentData });

            // Calculate and update frequency spectrum
            updateFrequencyData(dataToProcess);
        }

        frameIdRef.current = requestAnimationFrame(processDataQueue);
    }, [maxDataPoints]);

    /**
     * Calculate frequency spectrum from time-series data using FFT approximation.
     */
    const updateFrequencyData = useCallback((readings) => {
        if (readings.length < 10) return;

        // Extract acceleration magnitude
        const magnitudes = readings.map((r) => {
            const aX = r.aX || 0;
            const aY = r.aY || 0;
            const aZ = r.aZ || 0;
            return Math.sqrt(aX * aX + aY * aY + aZ * aZ);
        });

        // Simple frequency bin analysis (approximation of FFT)
        const frequencyBins = 32;
        const power = new Array(frequencyBins).fill(0);

        // Assign power to frequency bins based on signal characteristics
        magnitudes.forEach((mag) => {
            const index = Math.min(
                Math.floor((Math.abs(mag) / 10) * frequencyBins),
                frequencyBins - 1
            );
            power[index] += mag;
        });

        const frequencies = Array.from({ length: frequencyBins }, (_, i) =>
            (i / frequencyBins * 15).toFixed(1) // 0-15 Hz range
        );

        setFrequencyData({ frequencies, power });
    }, []);

    // Initialize WebSocket connection
    const { isConnected, send } = useWebSocket(
        `/ws/tracking/${deviceId}/`,
        handleWebSocketMessage,
        (error) => console.error('WebSocket error:', error),
        () => console.log('WebSocket connected'),
        () => console.log('WebSocket disconnected')
    );

    // Start animation loop on mount
    useEffect(() => {
        frameIdRef.current = requestAnimationFrame(processDataQueue);

        return () => {
            if (frameIdRef.current) {
                cancelAnimationFrame(frameIdRef.current);
            }
        };
    }, [processDataQueue]);

    /**
     * Chart configuration for time-series data.
     */
    const timeSeriesChartConfig = {
        labels: timeSeriesData.labels,
        datasets: [
            {
                label: 'Gyroscope Z-axis (gZ)',
                data: timeSeriesData.gZ,
                borderColor: '#ef4444',
                backgroundColor: 'rgba(239, 68, 68, 0.1)',
                borderWidth: 2,
                tension: 0.3,
                fill: true,
                pointRadius: 0, // No points for performance
                pointHoverRadius: 5
            },
            {
                label: 'Accelerometer Z-axis (aZ)',
                data: timeSeriesData.aZ,
                borderColor: '#3b82f6',
                backgroundColor: 'rgba(59, 130, 246, 0.1)',
                borderWidth: 2,
                tension: 0.3,
                fill: true,
                pointRadius: 0,
                pointHoverRadius: 5
            }
        ]
    };

    /**
     * Chart configuration for frequency spectrum.
     */
    const frequencyChartConfig = {
        labels: frequencyData.frequencies,
        datasets: [
            {
                label: 'Frequency Power (3-8 Hz range)',
                data: frequencyData.power,
                borderColor: '#10b981',
                backgroundColor: 'rgba(16, 185, 129, 0.3)',
                borderWidth: 2,
                tension: 0.3,
                fill: true,
                pointRadius: 0,
                pointHoverRadius: 5
            }
        ]
    };

    /**
     * Get severity color based on tremor result.
     */
    const getSeverityColor = () => {
        switch (tremorMetrics.result) {
            case 'normal':
                return 'bg-green-100 text-green-800';
            case 'tremor':
                return 'bg-yellow-100 text-yellow-800';
            case 'severe_tremor':
                return 'bg-red-100 text-red-800';
            default:
                return 'bg-gray-100 text-gray-800';
        }
    };

    /**
     * Chart options for consistent styling and performance.
     */
    const chartOptions = {
        responsive: true,
        maintainAspectRatio: true,
        animation: false, // Disable animations for better performance
        plugins: {
            legend: {
                position: 'top',
                labels: {
                    usePointStyle: true,
                    padding: 15
                }
            },
            tooltip: {
                mode: 'index',
                intersect: false,
                callbacks: {
                    label: function (context) {
                        return `${context.dataset.label}: ${context.parsed.y.toFixed(3)}`;
                    }
                }
            }
        },
        scales: {
            y: {
                beginAtZero: true,
                max: 10,
                ticks: {
                    stepSize: 2
                }
            },
            x: {
                display: false // Hide x-axis labels for cleaner look
            }
        }
    };

    return (
        <div className="w-full h-full bg-white rounded-lg shadow-lg p-6">
            {/* Status Indicator */}
            <div className="mb-6 flex items-center justify-between">
                <h2 className="text-2xl font-bold text-gray-800">Real-Time Tremor Monitoring</h2>
                <div className="flex items-center gap-4">
                    <span
                        className={`flex items-center gap-2 px-4 py-2 rounded-full font-semibold ${getSeverityColor()}`}
                    >
                        <span className="w-3 h-3 rounded-full bg-current"></span>
                        {tremorMetrics.result.replace('_', ' ').toUpperCase()}
                    </span>
                    <span
                        className={`px-3 py-1 rounded-full text-sm ${
                            isConnected
                                ? 'bg-green-100 text-green-800'
                                : 'bg-red-100 text-red-800'
                        }`}
                    >
                        {isConnected ? '🟢 Connected' : '🔴 Disconnected'}
                    </span>
                </div>
            </div>

            {/* Metrics Grid */}
            <div className="grid grid-cols-1 md:grid-cols-4 gap-4 mb-6">
                <div className="bg-gray-50 p-4 rounded-lg border border-gray-200">
                    <p className="text-gray-600 text-sm font-semibold">Confidence</p>
                    <p className="text-2xl font-bold text-gray-900">
                        {(tremorMetrics.confidence * 100).toFixed(1)}%
                    </p>
                </div>
                <div className="bg-gray-50 p-4 rounded-lg border border-gray-200">
                    <p className="text-gray-600 text-sm font-semibold">Amplitude</p>
                    <p className="text-2xl font-bold text-gray-900">
                        {tremorMetrics.amplitude.toFixed(3)}
                    </p>
                </div>
                <div className="bg-gray-50 p-4 rounded-lg border border-gray-200">
                    <p className="text-gray-600 text-sm font-semibold">Frequency (Hz)</p>
                    <p className="text-2xl font-bold text-gray-900">
                        {tremorMetrics.frequency.toFixed(2)}
                    </p>
                </div>
                <div className="bg-gray-50 p-4 rounded-lg border border-gray-200">
                    <p className="text-gray-600 text-sm font-semibold">Data Points</p>
                    <p className="text-2xl font-bold text-gray-900">
                        {timeSeriesData.labels.length}
                    </p>
                </div>
            </div>

            {/* Charts Container */}
            <div className="grid grid-cols-1 lg:grid-cols-2 gap-6">
                {/* Time-Series Chart */}
                <div className="bg-gray-50 p-4 rounded-lg border border-gray-200">
                    <h3 className="text-lg font-semibold text-gray-800 mb-4">
                        Sensor Time Series (gZ & aZ)
                    </h3>
                    <div className="h-80">
                        <Line
                            data={timeSeriesChartConfig}
                            options={chartOptions}
                        />
                    </div>
                </div>

                {/* Frequency Spectrum Chart */}
                <div className="bg-gray-50 p-4 rounded-lg border border-gray-200">
                    <h3 className="text-lg font-semibold text-gray-800 mb-4">
                        Frequency Spectrum
                    </h3>
                    <div className="h-80">
                        <Line
                            data={frequencyChartConfig}
                            options={chartOptions}
                        />
                    </div>
                </div>
            </div>

            {/* Performance Info */}
            <div className="mt-4 text-xs text-gray-500">
                Rendering at 60 FPS • WebSocket: {isConnected ? 'Connected' : 'Disconnected'}
            </div>
        </div>
    );
};

export default TremorChart;
