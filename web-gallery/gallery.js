(() => {
    'use strict';
    const version = '6.10.0';
    const cdn = 'https://source.zoom.us';
    const lib = `${cdn}/${version}/lib`;
    const intro = document.getElementById('galleryIntro');
    const status = document.getElementById('galleryStatus');
    const button = document.getElementById('galleryConnect');
    const meetingRoot = document.getElementById('zmmtg-root');
    let session;
    let busy = false;
    let joined = false;

    function showError(message) {
        busy = false;
        intro.hidden = false;
        meetingRoot.style.display = 'none';
        status.textContent = message;
        button.disabled = false;
    }

    function loadScript(url) {
        return new Promise((resolve, reject) => {
            const script = document.createElement('script');
            const timer = setTimeout(() => {
                script.remove();
                reject(new Error('SDK download timed out'));
            }, 20000);
            script.src = url;
            script.onload = () => { clearTimeout(timer); resolve(); };
            script.onerror = () => {
                clearTimeout(timer);
                script.remove();
                reject(new Error('SDK download failed'));
            };
            document.head.appendChild(script);
        });
    }

    window.configureMeetingGallery = (details) => {
        if (session || joined || !details || !/^\d{9,11}$/.test(details.meetingNumber) || !details.signature)
            return false;
        session = details;
        status.textContent = 'Join as a participant to see the meeting gallery.';
        button.disabled = false;
        return true;
    };

    button.addEventListener('click', async () => {
        if (!session || busy || joined) return;
        busy = true;
        button.disabled = true;
        status.textContent = 'Loading Zoom Meeting SDK…';
        try {
            if (!window.ZoomMtg) {
                for (const dependency of ['react', 'react-dom', 'redux', 'redux-thunk', 'react-redux', 'lodash']) {
                    await loadScript(`${lib}/vendor/${dependency}.min.js`);
                }
                await loadScript(`${cdn}/zoom-meeting-${version}.min.js`);
            }
            const zoom = window.ZoomMtg;
            zoom.setZoomJSLib(lib, '/av');
            zoom.preLoadWasm();
            zoom.prepareWebSDK();
            zoom.init({
                leaveUrl: window.location.origin + '/ended',
                leaveOnPageUnload: true,
                defaultView: 'gallery',
                theme: 'dark',
                enableHD: false,
                enableFullHD: false,
                disableRecord: true,
                disablePreview: true,
                patchJsMedia: true,
                disableCORP: !window.crossOriginIsolated,
                isShowJoiningErrorDialog: false,
                success: () => {
                    intro.hidden = true;
                    meetingRoot.style.display = 'block';
                    zoom.join({
                        meetingNumber: session.meetingNumber,
                        passWord: session.passWord || '',
                        userName: session.userName || 'Bigbuddi',
                        signature: session.signature,
                        success: () => {
                            joined = true;
                            session = null;
                        },
                        error: () => showError('Zoom could not join. Check the meeting code, app authorization and host admission settings.')
                    });
                },
                error: () => showError('Zoom could not initialize in this browser engine.')
            });
        } catch {
            showError('Unable to load the Zoom gallery. Check internet access and browser compatibility.');
        }
    });
})();
