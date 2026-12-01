// usage: node unrar.mjs <file.rar> <outdir>   (needs: npm i node-unrar-js)
import { createExtractorFromFile } from 'node-unrar-js';
import fs from 'fs';
const [,, src, dst] = process.argv;
fs.mkdirSync(dst, { recursive: true });
const ex = await createExtractorFromFile({ filepath: src, targetPath: dst });
let n = 0; for (const f of ex.extract().files) { n++; }
console.log('unrar', src, '->', dst, n, 'entries');
