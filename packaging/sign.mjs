import { constants, createHash, createPrivateKey, createPublicKey, sign } from 'node:crypto';
import { readFileSync, writeFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';

export function publicModulus(key) {
    const { kty, e, n } = createPublicKey(key).export({ format: 'jwk' });
    if (kty !== 'RSA' || e !== 'AQAB' || key.asymmetricKeyDetails.modulusLength !== 3072)
        throw new Error('Expected an RSA-3072 key with exponent 65537');
    return Buffer.from(n, 'base64url').toString('base64');
}

export function signUpdate(key, version, installer) {
    const payload = Buffer.from(JSON.stringify({
        version, size: installer.length,
        sha256: createHash('sha256').update(installer).digest('hex'),
    }));
    const signature = sign('sha256', payload, {
        key, padding: constants.RSA_PKCS1_PSS_PADDING, saltLength: 32,
    });
    return JSON.stringify({
        payload: payload.toString('base64'), signature: signature.toString('base64'),
    });
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    if (!process.env.UPDATE_PRIVATE_KEY)
        throw new Error('Configure UPDATE_PRIVATE_KEY before publishing a release');
    const key = createPrivateKey(process.env.UPDATE_PRIVATE_KEY);
    const modulus = publicModulus(key);
    const [, , command, dir, version] = process.argv;
    if (command === 'public') {
        console.log(modulus);
    } else if (command === 'sign' && /^\d{1,5}\.\d{1,5}\.\d{1,5}$/.test(version)) {
        if (modulus !== process.env.UPDATE_MODULUS)
            throw new Error('Signing key differs from the public key used for this build');
        const installer = readFileSync(resolve(dir, 'AutoClicker-v' + version + '-Setup.exe'));
        writeFileSync(resolve(dir, 'update.json'), signUpdate(key, version, installer));
    } else {
        throw new Error('Expected public or sign <output directory> <version>');
    }
}
