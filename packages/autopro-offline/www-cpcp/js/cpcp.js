/**
 * cpcp - CarPlay Direct Control Frontend
 * Touch handling, API calls, and UI management
 * Direct libcarplay.so control mode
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
    let screenCapturing = false;
    let audioCapturing = false;

    // DOM Elements
    const touchpad = document.getElementById('touchpad');
    const touchIndicator = document.getElementById('touch-indicator');
    const statusDot = document.getElementById('status-dot');
    const statusText = document.getElementById('status-text');
    const modeInfo = document.getElementById('mode-info');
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
                showToast(result.message || 'Error', true);
                return null;
            }
            return result;
        } catch (err) {
            console.error('API error:', err);
            showToast('Connection failed', true);
            return null;
        }
    }

    // Toast notification
    function showToast(message, isError = false, duration = 2000) {
        let toast = document.querySelector('.cpcp-toast');
        if (!toast) {
            toast = document.createElement('div');
            toast.className = 'cpcp-toast';
            document.body.appendChild(toast);
        }
        toast.textContent = message;
        toast.classList.toggle('error', isError);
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

            // Update mode info
            if (result.mode === 'direct') {
                modeInfo.textContent = `${result.device_id} | ${result.bt_mac}`;
            } else {
                modeInfo.textContent = result.library || 'Unknown';
            }
        } else {
            isConnected = false;
            statusDot.className = 'status-dot disconnected';
            statusText.textContent = 'Offline';
            modeInfo.textContent = 'Not connected';
        }
    }

    function startStatusPolling() {
        updateStatus();
        updateCaptureStatus();
        statusPollTimer = setInterval(() => {
            updateStatus();
            updateCaptureStatus();
        }, STATUS_POLL_INTERVAL);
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
            showToast('Siri activated');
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
            // Knob press - send as touch at center
            api('/touch', { x: DISPLAY_WIDTH / 2, y: DISPLAY_HEIGHT / 2, action: 'tap' });
        });

        document.getElementById('btn-knob-right').addEventListener('click', () => {
            api('/knob', { direction: 1, clicks: 1 });
        });

        // Phone
        document.getElementById('btn-answer').addEventListener('click', () => {
            api('/phone', { action: 'answer' });
            showToast('Answering call');
        });

        document.getElementById('btn-hangup').addEventListener('click', () => {
            api('/phone', { action: 'hangup' });
            showToast('Call ended');
        });

        // Session
        document.getElementById('btn-start').addEventListener('click', () => {
            api('/session', { action: 'start' }).then(() => {
                showToast('Session starting...');
                setTimeout(updateStatus, 500);
            });
        });

        document.getElementById('btn-stop').addEventListener('click', () => {
            api('/session', { action: 'stop' }).then(() => {
                showToast('Session stopped');
                setTimeout(updateStatus, 500);
            });
        });

        document.getElementById('btn-restart').addEventListener('click', () => {
            api('/session', { action: 'restart' }).then(() => {
                showToast('Session restarting...');
                setTimeout(updateStatus, 1000);
            });
        });

        // Volume
        volumeSlider.addEventListener('input', () => {
            volumeValue.textContent = volumeSlider.value;
        });

        volumeSlider.addEventListener('change', () => {
            api('/volume', { level: parseInt(volumeSlider.value) });
        });

        // Capture controls
        const btnScreenCapture = document.getElementById('btn-screen-capture');
        const btnAudioCapture = document.getElementById('btn-audio-capture');
        const btnKeyframe = document.getElementById('btn-keyframe');
        const screenFrames = document.getElementById('screen-frames');
        const audioSamples = document.getElementById('audio-samples');

        if (btnScreenCapture) {
            btnScreenCapture.addEventListener('click', async () => {
                screenCapturing = !screenCapturing;
                const action = screenCapturing ? 'start' : 'stop';
                const result = await api('/capture/screen', { action: action });
                if (result) {
                    btnScreenCapture.classList.toggle('active', screenCapturing);
                    showToast(`Screen capture ${action}ed`);
                } else {
                    screenCapturing = !screenCapturing; // revert state
                }
            });
        }

        if (btnAudioCapture) {
            btnAudioCapture.addEventListener('click', async () => {
                audioCapturing = !audioCapturing;
                const action = audioCapturing ? 'start' : 'stop';
                const result = await api('/capture/audio', { action: action });
                if (result) {
                    btnAudioCapture.classList.toggle('active', audioCapturing);
                    showToast(`Audio capture ${action}ed`);
                } else {
                    audioCapturing = !audioCapturing; // revert state
                }
            });
        }

        if (btnKeyframe) {
            btnKeyframe.addEventListener('click', () => {
                api('/keyframe');
                showToast('Keyframe requested');
            });
        }

        // Audio duck controls
        const btnDuck = document.getElementById('btn-duck');
        const btnUnduck = document.getElementById('btn-unduck');

        if (btnDuck) {
            btnDuck.addEventListener('click', () => {
                api('/duck', { action: 'duck' });
                showToast('Audio ducked');
            });
        }

        if (btnUnduck) {
            btnUnduck.addEventListener('click', () => {
                api('/duck', { action: 'unduck' });
                showToast('Audio unducked');
            });
        }

        // Add press feedback to all buttons
        document.querySelectorAll('.cpcp-btn').forEach(btn => {
            btn.addEventListener('touchstart', () => btn.classList.add('pressed'));
            btn.addEventListener('touchend', () => btn.classList.remove('pressed'));
            btn.addEventListener('touchcancel', () => btn.classList.remove('pressed'));
            btn.addEventListener('mousedown', () => btn.classList.add('pressed'));
            btn.addEventListener('mouseup', () => btn.classList.remove('pressed'));
            btn.addEventListener('mouseleave', () => btn.classList.remove('pressed'));
        });
    }

    // Update capture status from API
    async function updateCaptureStatus() {
        const result = await api('/capture/status');
        if (result) {
            const screenFrames = document.getElementById('screen-frames');
            const audioSamples = document.getElementById('audio-samples');
            const btnScreenCapture = document.getElementById('btn-screen-capture');
            const btnAudioCapture = document.getElementById('btn-audio-capture');

            if (screenFrames) screenFrames.textContent = result.screen.frames;
            if (audioSamples) audioSamples.textContent = result.audio.samples;

            // Sync button state with actual capture state
            screenCapturing = result.screen.active;
            audioCapturing = result.audio.active;
            if (btnScreenCapture) btnScreenCapture.classList.toggle('active', screenCapturing);
            if (btnAudioCapture) btnAudioCapture.classList.toggle('active', audioCapturing);
        }
    }

    // Fetch detailed info on startup
    async function fetchInfo() {
        const info = await api('/info');
        if (info) {
            console.log('cpcp info:', info);
            if (!info.library_loaded) {
                showToast('Library not loaded!', true, 5000);
            }
            // Log capture capabilities
            console.log('Capture capabilities:', {
                screen: info.capabilities?.screen_capture,
                audio: info.capabilities?.audio_capture,
                volume: info.capabilities?.volume_control,
                keyframe: info.capabilities?.keyframe_request,
                duck: info.capabilities?.audio_duck
            });
        }
    }

    // Initialize
    function init() {
        setupTouchpad();
        setupButtons();
        startStatusPolling();
        fetchInfo();
        console.log('cpcp initialized - Direct libcarplay.so mode');
    }

    // Start when DOM ready
    if (document.readyState === 'loading') {
        document.addEventListener('DOMContentLoaded', init);
    } else {
        init();
    }
})();
