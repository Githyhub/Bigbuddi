#!/usr/bin/env bash
# ==============================================================================
# OpenRoom - PulseAudio & PipeWire Hardware Echo Cancellation Setup
# Compatible with Ubuntu 20.04, 22.04, and 24.04 (x86_64 & ARM64)
# ==============================================================================

set -euo pipefail

echo "=================================================="
echo " OpenRoom: Configuring WebRTC Echo Cancellation   "
echo "=================================================="

# Check for pactl command
if ! command -v pactl &>/dev/null; then
    echo "[!] pactl not found. Installing pulseaudio-utils..."
    sudo apt-get update -y && sudo apt-get install -y pulseaudio-utils
fi

# Load module-echo-cancel with webrtc engine
if pactl list modules short | grep -q "module-echo-cancel"; then
    echo "[✓] module-echo-cancel is already active."
else
    echo "[*] Loading module-echo-cancel with WebRTC AEC..."
    pactl load-module module-echo-cancel \
        aec_method=webrtc \
        source_name=OpenRoom_Mic_AEC \
        sink_name=OpenRoom_Speaker_AEC \
        source_properties=device.description="OpenRoom_Echo_Cancelled_Microphone" \
        sink_properties=device.description="OpenRoom_Echo_Cancelled_Speakers"
fi

# Set as default source and sink
pactl set-default-source OpenRoom_Mic_AEC || true
pactl set-default-sink OpenRoom_Speaker_AEC || true

# Persist in user config ~/.config/pulse/default.pa if requested
USER_PA="$HOME/.config/pulse/default.pa"
mkdir -p "$HOME/.config/pulse"
if [ ! -f "$USER_PA" ]; then
    cp /etc/pulse/default.pa "$USER_PA" 2>/dev/null || true
fi

if ! grep -q "OpenRoom_Mic_AEC" "$USER_PA" 2>/dev/null; then
    echo "" >> "$USER_PA"
    echo "# OpenRoom Conference Room WebRTC Echo Cancellation" >> "$USER_PA"
    echo "load-module module-echo-cancel aec_method=webrtc source_name=OpenRoom_Mic_AEC sink_name=OpenRoom_Speaker_AEC" >> "$USER_PA"
    echo "set-default-source OpenRoom_Mic_AEC" >> "$USER_PA"
    echo "set-default-sink OpenRoom_Speaker_AEC" >> "$USER_PA"
    echo "[✓] Persisted configuration to $USER_PA"
fi

echo "[✓] Audio hardware echo cancellation setup complete!"
