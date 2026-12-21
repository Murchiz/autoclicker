import { generateKeyPairSync } from 'node:crypto';
import { spawnSync } from 'node:child_process';
import { publicModulus, signUpdate } from '../packaging/sign.mjs';

const { privateKey } = generateKeyPairSync('rsa', { modulusLength: 3072 });
const installer = Buffer.from('mock installer');
const result = spawnSync(process.argv[2], [], {
    stdio: 'inherit',
    env: {
        ...process.env,
        TEST_MODULUS: publicModulus(privateKey),
        TEST_UPDATE: signUpdate(privateKey, '1.10.0', installer),
        TEST_PRERELEASE: signUpdate(privateKey, '1.11.0-beta', installer),
    },
});
if (result.error) throw result.error;
process.exitCode = result.status ?? 1;
