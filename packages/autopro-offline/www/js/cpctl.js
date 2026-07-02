/**
 * cpctl - CarPlay Control Frontend
 * Touch handling, API calls, and UI management
 */

(function() {
    'use strict';

    // Configuration
    const API_BASE = '/api';
    const DISPLAY_WIDTH = 800;
    const DISPLAY_HEIGHT = 480;
    const STATUS_POLL_INTERVAL = 3000;

    // State
    let isConnected = false;
    let statusPollTimer = null;

    // DOM Elements
    const touchpad = document.getElementById('touchpad');
    const touchIndicator = document.getElementById('touch-indicator');
    const statusDot = document.getElementById('status-dot');
    const statusText = document.getElementById('status-text');
    const volumeSlider = document.getElementById('volume-slider');
    const volumeValue = document.getElementById('volume-value');

    // API helper
    async function api(endpoint, data = null) {
        const options = {
            method: data ? 'POST' : 'GET',
            headers: { 'Content-Type': 'application/json' }
        };
        if (data) {
            options.body = JSON.stringify(data);
        }

        try {
            const response = await fetch(API_BASE + endpoint, options);
            const result = await response.json();
            if (result.status === 'error') {
                showToast(result.message || 'Error');
                return null;
            }
            return result;
        } catch (err) {
            console.error('API error:', err);
            showToast('Connection failed');
            return null;
        }
    }

    // Toast notification
    function showToast(message, duration = 2000) {
        let toast = document.querySelector('.cpctl-toast');
        if (!toast) {
            toast = document.createElement('div');
            toast.className = 'cpctl-toast';
            document.body.appendChild(toast);
        }
        toast.textContent = message;
        toast.classList.add('show');
        setTimeout(() => toast.classList.remove('show'), duration);
    }

    // Status polling
    async function updateStatus() {
        const result = await api('/status');
        if (result) {
            isConnected = result.connected;
            statusDot.className = 'status-dot ' + (isConnected ? 'connected' : 'disconnected');
            statusText.textContent = isConnected ? 'Connected' : 'Disconnected';
        } else {
            isConnected = false;
            statusDot.className = 'status-dot disconnected';
            statusText.textContent = 'Offline';
        }
    }

    function startStatusPolling() {
        updateStatus();
        statusPollTimer = setInterval(updateStatus, STATUS_POLL_INTERVAL);
    }

    // Touch handling
    function setupTouchpad() {
        let activeTouch = null;
        let touchStartPos = null;

        function getTouchPos(e) {
            const rect = touchpad.getBoundingClientRect();
            const touch = e.touches ? e.touches[0] : e;
            const x = touch.clientX - rect.left;
            const y = touch.clientY - rect.top;
            return { x, y };
        }

        function mapToDisplay(pos) {
            const rect = touchpad.getBoundingClientRect();
            return {
                x: Math.round((pos.x / rect.width) * DISPLAY_WIDTH),
                y: Math.round((pos.y / rect.height) * DISPLAY_HEIGHT)
            };
        }

        function showIndicator(pos) {
            touchIndicator.style.left = pos.x + 'px';
            touchIndicator.style.top = pos.y + 'px';
            touchIndicator.classList.add('active');
        }

        function hideIndicator() {
            touchIndicator.classList.remove('active');
        }

        function handleTouchStart(e) {
            e.preventDefault();
            const pos = getTouchPos(e);
            touchStartPos = pos;
            activeTouch = true;
            showIndicator(pos);

            const displayPos = mapToDisplay(pos);
            api('/touch', { x: displayPos.x, y: displayPos.y, action: 'down', finger: 0 });
        }

        function handleTouchMove(e) {
            e.preventDefault();
            if (!activeTouch) return;

            const pos = getTouchPos(e);
            showIndicator(pos);

            const displayPos = mapToDisplay(pos);
            api('/touch', { x: displayPos.x, y: displayPos.y, action: 'move', finger: 0 });
        }

        function handleTouchEnd(e) {
            e.preventDefault();
            if (!activeTouch) return;

            const pos = touchStartPos || getTouchPos(e);
            hideIndicator();

            const displayPos = mapToDisplay(pos);
            api('/touch', { x: displayPos.x, y: displayPos.y, action: 'up', finger: 0 });

            activeTouch = null;
            touchStartPos = null;
        }

        // Touch events
        touchpad.addEventListener('touchstart', handleTouchStart, { passive: false });
        touchpad.addEventListener('touchmove', handleTouchMove, { passive: false });
        touchpad.addEventListener('touchend', handleTouchEnd, { passive: false });
        touchpad.addEventListener('touchcancel', handleTouchEnd, { passive: false });

        // Mouse events (for desktop testing)
        touchpad.addEventListener('mousedown', handleTouchStart);
        touchpad.addEventListener('mousemove', (e) => { if (activeTouch) handleTouchMove(e); });
        touchpad.addEventListener('mouseup', handleTouchEnd);
        touchpad.addEventListener('mouseleave', handleTouchEnd);
    }

    // Button handlers
    function setupButtons() {
        // Navigation
        document.getElementById('btn-siri').addEventListener('click', () => {
            api('/siri', { action: 'start' });
        });

        document.getElementById('btn-home').addEventListener('click', () => {
            api('/nav', { action: 'home' });
        });

        document.getElementById('btn-back').addEventListener('click', () => {
            api('/nav', { action: 'back' });
        });

        // Media
        document.getElementById('btn-prev').addEventListener('click', () => {
            api('/media', { action: 'prev' });
        });

        document.getElementById('btn-playpause').addEventListener('click', () => {
            api('/media', { action: 'play' });
        });

        document.getElementById('btn-next').addEventListener('click', () => {
            api('/media', { action: 'next' });
        });

        // Knob
        document.getElementById('btn-knob-left').addEventListener('click', () => {
            api('/knob', { direction: -1, clicks: 1 });
        });

        document.getElementById('btn-knob-press').addEventListener('click', () => {
            // Knob press - send as touch at center or special command
            api('/touch', { x: DISPLAY_WIDTH / 2, y: DISPLAY_HEIGHT / 2, action: 'tap' });
        });

        document.getElementById('btn-knob-right').addEventListener('click', () => {
            api('/knob', { direction: 1, clicks: 1 });
        });

        // Phone
        document.getElementById('btn-answer').addEventListener('click', () => {
            api('/phone', { action: 'answer' });
        });

        document.getElementById('btn-hangup').addEventListener('click', () => {
            api('/phone', { action: 'hangup' });
        });

        // Session
        document.getElementById('btn-start').addEventListener('click', () => {
            api('/session', { action: 'start' }).then(updateStatus);
        });

        document.getElementById('btn-stop').addEventListener('click', () => {
            api('/session', { action: 'stop' }).then(updateStatus);
        });

        document.getElementById('btn-restart').addEventListener('click', () => {
            api('/session', { action: 'restart' }).then(updateStatus);
        });

        // Volume
        volumeSlider.addEventListener('input', () => {
            volumeValue.textContent = volumeSlider.value;
        });

        volumeSlider.addEventListener('change', () => {
            api('/volume', { level: parseInt(volumeSlider.value) });
        });

        // Add press feedback to all buttons
        document.querySelectorAll('.cpctl-btn').forEach(btn => {
            btn.addEventListener('touchstart', () => btn.classList.add('pressed'));
            btn.addEventListener('touchend', () => btn.classList.remove('pressed'));
            btn.addEventListener('touchcancel', () => btn.classList.remove('pressed'));
            btn.addEventListener('mousedown', () => btn.classList.add('pressed'));
            btn.addEventListener('mouseup', () => btn.classList.remove('pressed'));
            btn.addEventListener('mouseleave', () => btn.classList.remove('pressed'));
        });
    }

    // Initialize
    function init() {
        setupTouchpad();
        setupButtons();
        startStatusPolling();
        console.log('cpctl initialized');
    }

    // Start when DOM ready
    if (document.readyState === 'loading') {
        document.addEventListener('DOMContentLoaded', init);
    } else {
        init();
    }
})();
