import { build } from 'esbuild';
import { createHash } from 'node:crypto';
import { mkdir, copyFile, readFile, writeFile, unlink, access } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { execFileSync } from 'node:child_process';

const root = fileURLToPath(new URL('../', import.meta.url));
const out = path.join(root, 'release', 'Dust Circuit');
const assets = path.join(out, 'assets'),
  licenses = path.join(out, 'licenses');
await Promise.all([mkdir(assets, { recursive: true }), mkdir(licenses, { recursive: true })]);
const files = {
  'assets/cinder-basin.webp': 'assets/cinder-basin.webp',
  'assets/venue-cinder.webp': 'assets/venue-cinder.webp',
  'assets/venue-relay.webp': 'assets/venue-relay.webp',
  'assets/venue-port.webp': 'assets/venue-port.webp',
  'assets/venue-caldera.webp': 'assets/venue-caldera.webp',
  'assets/circuit.ico': 'assets/circuit.ico',
  'src/index.html': 'index.html',
  'src/circuit.css': 'circuit.css',
  'src/game.css': 'game.css',
  'node_modules/@fontsource/barlow/files/barlow-latin-400-normal.woff2': 'assets/barlow.woff2',
  'node_modules/@fontsource/barlow-condensed/files/barlow-condensed-latin-700-normal.woff2':
    'assets/condensed.woff2',
  'node_modules/@fontsource/barlow-condensed/files/barlow-condensed-latin-800-italic.woff2':
    'assets/display.woff2',
  'node_modules/@fontsource/ibm-plex-mono/files/ibm-plex-mono-latin-400-normal.woff2':
    'assets/mono.woff2',
  'node_modules/three/LICENSE': 'licenses/three.txt',
  'node_modules/@fontsource/barlow/LICENSE': 'licenses/barlow.txt',
  'node_modules/@fontsource/barlow-condensed/LICENSE': 'licenses/barlow-condensed.txt',
  'node_modules/@fontsource/ibm-plex-mono/LICENSE': 'licenses/ibm-plex-mono.txt',
  'HOW-TO-PLAY.txt': 'HOW-TO-PLAY.txt',
  'DEVELOPMENT.md': 'DEVELOPMENT.md',
  'assets/rally/CREDITS.txt': 'licenses/environment-art.txt',
};
await Promise.all(
  Object.entries(files).map(([from, to]) => copyFile(path.join(root, from), path.join(out, to))),
);
await build({
  entryPoints: [path.join(root, 'src', 'main.js')],
  outfile: path.join(out, 'game.js'),
  bundle: true,
  format: 'iife',
  platform: 'browser',
  target: 'es2020',
  minify: true,
  legalComments: 'inline',
  loader: { '.webp': 'dataurl', '.hdr': 'binary', '.mesh': 'binary', '.dem': 'binary' },
});
// Embedded font URLs also work in browsers that isolate local-file font origins.
let css = await readFile(path.join(out, 'game.css'), 'utf8');
for (const name of ['barlow', 'condensed', 'display', 'mono']) {
  const font = path.join(assets, name + '.woff2');
  css = css.replace(
    'url(assets/' + name + '.woff2)',
    'url(data:font/woff2;base64,' + (await readFile(font)).toString('base64') + ')',
  );
  await unlink(font);
}
await writeFile(path.join(out, 'game.css'), css);
if (process.platform === 'win32') {
  const sdkVersion = '1.0.3650.58';
  const sdk = path.join(root, 'node_modules', '.cache', 'webview2-sdk-' + sdkVersion);
  const sdkArchive = path.join(sdk, 'sdk.zip');
  await mkdir(sdk, { recursive: true });
  let sdkBytes;
  try {
    sdkBytes = await readFile(sdkArchive);
  } catch (error) {
    if (error.code !== 'ENOENT') throw error;
  }
  if (!sdkBytes) {
    const response = await fetch(
      'https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/' +
        sdkVersion +
        '/microsoft.web.webview2.' +
        sdkVersion +
        '.nupkg',
    );
    if (!response.ok) throw new Error('WebView2 SDK download failed (' + response.status + ')');
    sdkBytes = Buffer.from(await response.arrayBuffer());
  }
  if (
    createHash('sha256').update(sdkBytes).digest('hex') !==
    '911a472128c82ac8baa0c486c23342cc9dd6e7dc50d754e676726642ca065c60'
  )
    throw new Error('WebView2 SDK checksum mismatch');
  await writeFile(sdkArchive, sdkBytes);
  execFileSync(
    'powershell.exe',
    [
      '-NoProfile',
      '-NonInteractive',
      '-Command',
      'Expand-Archive -LiteralPath $env:DUST_SDK_ARCHIVE -DestinationPath $env:DUST_SDK_PATH -Force',
    ],
    { env: { ...process.env, DUST_SDK_ARCHIVE: sdkArchive, DUST_SDK_PATH: sdk }, stdio: 'inherit' },
  );
  const core = 'Microsoft.Web.WebView2.Core.dll',
    forms = 'Microsoft.Web.WebView2.WinForms.dll';
  await Promise.all([
    ...[core, forms].map((name) =>
      copyFile(path.join(sdk, 'lib', 'net462', name), path.join(out, name)),
    ),
    copyFile(
      path.join(sdk, 'runtimes', 'win-x64', 'native', 'WebView2Loader.dll'),
      path.join(out, 'WebView2Loader.dll'),
    ),
    copyFile(path.join(sdk, 'LICENSE.txt'), path.join(licenses, 'webview2.txt')),
    copyFile(path.join(sdk, 'NOTICE.txt'), path.join(licenses, 'webview2-notice.txt')),
  ]);
  const compiler = path.join(
    process.env.WINDIR,
    'Microsoft.NET',
    'Framework64',
    'v4.0.30319',
    'csc.exe',
  );
  await access(compiler);
  execFileSync(
    compiler,
    [
      '/nologo',
      '/target:winexe',
      '/optimize+',
      '/r:System.Windows.Forms.dll',
      '/r:System.Drawing.dll',
      '/platform:x64',
      '/codepage:65001',
      '/r:' + path.join(out, core),
      '/r:' + path.join(out, forms),
      '/win32icon:' + path.join(assets, 'circuit.ico'),
      '/out:' + path.join(out, 'Dust Circuit.exe'),
      path.join(root, 'scripts', 'Launcher.cs'),
    ],
    { stdio: 'inherit' },
  );
  const archive = path.join(root, 'release', 'Dust-Circuit-Windows.zip');
  execFileSync(
    'powershell.exe',
    [
      '-NoProfile',
      '-NonInteractive',
      '-Command',
      'Compress-Archive -LiteralPath $env:DUST_BUILD_FOLDER -DestinationPath $env:DUST_BUILD_ZIP -Force',
    ],
    { env: { ...process.env, DUST_BUILD_FOLDER: out, DUST_BUILD_ZIP: archive }, stdio: 'inherit' },
  );
  console.log(archive);
}
console.log(out);
