import frida
import time

JS_CODE = r"""
'use strict';

const m = Process.getModuleByName('Minecraft.Windows.exe');

function readHex(address, size) {
    const bytes = new Uint8Array(address.readByteArray(size));

    return Array.from(bytes, b =>
        b.toString(16).padStart(2, '0')
    ).join(' ').toUpperCase();
}

send('[MODULE PATH] ' + m.path);
send('[MODULE BASE] ' + m.base);
send('[MODULE SIZE] 0x' + m.size.toString(16));

const offsets = [0x4453950, 0x4455A00];

for (const offset of offsets) {
    const address = m.base.add(offset);

    try {
        const range = Process.findRangeByAddress(address);

        send(
            '\n[RVA 0x' + offset.toString(16) + ']\n' +
            'Address: ' + address + '\n' +
            'Protection: ' + (range ? range.protection : 'unknown') + '\n' +
            'Bytes: ' + readHex(address, 48)
        );
    } catch (e) {
        send(
            '\n[RVA 0x' + offset.toString(16) + ']\n' +
            'Address: ' + address + '\n' +
            'ERROR: ' + e
        );
    }
}
"""

def on_message(message, data):
    if message['type'] == 'send':
        print(message['payload'], flush=True)
    elif message['type'] == 'error':
        print(message.get('stack', message), flush=True)

session = frida.attach('Minecraft.Windows.exe')

try:
    script = session.create_script(JS_CODE)
    script.on('message', on_message)
    script.load()
    time.sleep(2)
finally:
    session.detach()
