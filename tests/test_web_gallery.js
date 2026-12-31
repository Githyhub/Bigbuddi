const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const source = fs.readFileSync(path.join(__dirname, '../web-gallery/gallery.js'), 'utf8');

function fixture() {
    const button = {disabled: true, addEventListener(name, callback) { this[name] = callback; }};
    const intro = {hidden: false};
    const status = {textContent: ''};
    const meeting = {style: {display: 'none'}};
    const elements = {galleryIntro: intro, galleryStatus: status, galleryConnect: button, 'zmmtg-root': meeting};
    const state = {joinCalls: [], failNextJoin: false};
    const window = {
        location: {origin: 'http://127.0.0.1:12345'},
        ZoomMtg: {
            setZoomJSLib() {},
            preLoadWasm() {},
            prepareWebSDK() {},
            init(options) {
                state.init = options;
                options.success();
            },
            join(options) {
                state.joinCalls.push(options);
                if (state.failNextJoin) {
                    state.failNextJoin = false;
                    options.error();
                } else {
                    options.success();
                }
            }
        }
    };
    vm.runInNewContext(source, {window, document: {getElementById: id => elements[id]}});
    return {window, button, intro, status, meeting, state};
}

(async () => {
    const {window, button, intro, status, meeting, state} = fixture();
    assert.equal(window.configureMeetingGallery({meetingNumber: 'invalid', signature: 'fixture'}), false);
    assert.equal(button.disabled, true);
    const details = {meetingNumber: '123456789', signature: 'fixture.signature.value', passWord: 'fixture'};
    assert.equal(window.configureMeetingGallery(details), true);
    assert.equal(button.disabled, false);

    state.failNextJoin = true;
    await button.click();
    assert.equal(button.disabled, false);
    assert.equal(intro.hidden, false);
    assert.match(status.textContent, /could not join/);

    await button.click();
    const join = state.joinCalls[1];
    assert.equal(state.init.defaultView, 'gallery');
    assert.equal(state.init.enableHD, false);
    assert.equal(state.init.disableRecord, true);
    assert.equal(state.init.leaveUrl, 'http://127.0.0.1:12345/ended');
    assert.equal(join.meetingNumber, details.meetingNumber);
    assert.equal(join.signature, details.signature);
    assert.equal(join.passWord, details.passWord);
    assert.equal(join.userName, 'Bigbuddi');
    assert.equal('recordingToken' in join, false);
    assert.equal('zak' in join, false);
    assert.equal(meeting.style.display, 'block');
    assert.equal(intro.hidden, true);
    await button.click();
    assert.equal(state.joinCalls.length, 2);
})().catch(error => {
    console.error(error);
    process.exitCode = 1;
});
