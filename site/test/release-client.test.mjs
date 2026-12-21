import assert from 'node:assert/strict';
import test from 'node:test';

import {
  fetchLatestRelease,
  fetchRelease,
  selectReleaseAssets,
  verifyReleaseChecksum,
} from '../release-client.js';

test('selectReleaseAssets returns the v1.0 universal X3/X4 full install, firmware, and checksum', () => {
  const result = selectReleaseAssets({
    tag_name: 'v1.0.0',
    assets: [
      {
        name: 'xteink-pokemon-x3-x4-full-v1.0.0.zip',
        browser_download_url: 'https://example.test/full',
      },
      {
        name: 'firmware-x3-x4.bin',
        browser_download_url: 'https://example.test/firmware',
      },
      { name: 'SHA256SUMS.txt', browser_download_url: 'https://example.test/checksums' },
    ],
  });

  assert.deepEqual(result, {
    fullInstallUrl: 'https://example.test/full',
    firmwareUrl: 'https://example.test/firmware',
    checksumUrl: 'https://example.test/checksums',
    version: '1.0.0',
  });
});

test('selectReleaseAssets supports v0.2.0 Lite X3/X4 asset names', () => {
  const result = selectReleaseAssets({
    tag_name: 'v0.2.0',
    assets: [
      {
        name: 'xteink-pokemon-lite-x3-x4-v0.2.0.zip',
        browser_download_url: 'https://example.test/lite-full',
      },
      {
        name: 'firmware-x3-x4.bin',
        browser_download_url: 'https://example.test/lite-firmware',
      },
      { name: 'SHA256SUMS.txt', browser_download_url: 'https://example.test/lite-checksums' },
    ],
  });

  assert.deepEqual(result, {
    fullInstallUrl: 'https://example.test/lite-full',
    firmwareUrl: 'https://example.test/lite-firmware',
    checksumUrl: 'https://example.test/lite-checksums',
    version: '0.2.0',
  });
});

test('selectReleaseAssets still supports v0.1.x X3 asset names', () => {
  const result = selectReleaseAssets({
    tag_name: 'v0.1.1',
    assets: [
      {
        name: 'xteink-pokemon-x3-full-v0.1.1.zip',
        browser_download_url: 'https://example.test/v01-full',
      },
      {
        name: 'xteink-pokemon-x3-firmware-v0.1.1.bin',
        browser_download_url: 'https://example.test/v01-firmware',
      },
      { name: 'SHA256SUMS.txt', browser_download_url: 'https://example.test/v01-checksums' },
    ],
  });

  assert.deepEqual(result, {
    fullInstallUrl: 'https://example.test/v01-full',
    firmwareUrl: 'https://example.test/v01-firmware',
    checksumUrl: 'https://example.test/v01-checksums',
    version: '0.1.1',
  });
});

test('selectReleaseAssets rejects a release without firmware and checksum files', () => {
  assert.throws(
    () => selectReleaseAssets({ tag_name: 'v1.0.0', assets: [] }),
    /release is missing the X3\/X4 firmware or checksum/i,
  );
});

test('fetchLatestRelease falls back to the newest published prerelease', async () => {
  const requestedUrls = [];
  const fetchImpl = async (url) => {
    requestedUrls.push(url);
    if (url.endsWith('/latest')) {
      return { ok: false, status: 404 };
    }
    return {
      ok: true,
      json: async () => [
        { draft: true, tag_name: 'draft', assets: [] },
        {
          draft: false,
          tag_name: 'v1.0.0',
          assets: [
            {
              name: 'xteink-pokemon-x3-x4-full-v1.0.0.zip',
              browser_download_url: 'https://example.test/full',
            },
            {
              name: 'firmware-x3-x4.bin',
              browser_download_url: 'https://example.test/firmware',
            },
            { name: 'SHA256SUMS.txt', browser_download_url: 'https://example.test/checksums' },
          ],
        },
      ],
    };
  };

  const result = await fetchLatestRelease(fetchImpl);

  assert.match(requestedUrls[0], /releases\/latest$/);
  assert.match(requestedUrls[1], /releases\?per_page=/);
  assert.equal(result.version, '1.0.0');
  assert.equal(result.fullInstallUrl, 'https://example.test/full');
});

test('fetchLatestRelease reports a failed GitHub response', async () => {
  const fetchImpl = async () => ({ ok: false, status: 503 });
  await assert.rejects(() => fetchLatestRelease(fetchImpl), /release lookup failed \(503\)/i);
});

test('fetchRelease loads an explicitly requested release tag', async () => {
  let requestedUrl;
  const fetchImpl = async (url) => {
    requestedUrl = url;
    return {
      ok: true,
      json: async () => ({
        tag_name: 'v1.0.0',
        assets: [
          {
            name: 'xteink-pokemon-x3-x4-full-v1.0.0.zip',
            browser_download_url: 'https://example.test/full',
          },
          {
            name: 'firmware-x3-x4.bin',
            browser_download_url: 'https://example.test/firmware',
          },
          { name: 'SHA256SUMS.txt', browser_download_url: 'https://example.test/checksums' },
        ],
      }),
    };
  };

  const result = await fetchRelease('v1.0.0', fetchImpl);

  assert.match(requestedUrl, /releases\/tags\/v1\.0\.0$/);
  assert.equal(result.version, '1.0.0');
});

test('verifyReleaseChecksum selects the requested asset from a multi-file checksum list', async () => {
  const firmware = new TextEncoder().encode('x3 firmware');
  const digest = 'd544bfb52dd10be2aef2aeca42757cef80809bb98fed83a24db44552bc32918a';
  const filename = 'firmware-x3-x4.bin';

  await verifyReleaseChecksum(
    firmware,
    `${'0'.repeat(64)}  xteink-pokemon-x3-x4-full-v1.0.0.zip\n${digest}  ${filename}\n`,
    filename,
  );

  await assert.rejects(
    () => verifyReleaseChecksum(firmware, `${'0'.repeat(64)}  ${filename}\n`, filename),
    /checksum does not match/i,
  );
});
