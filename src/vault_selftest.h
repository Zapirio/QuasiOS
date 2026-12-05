// Temporary on-board test of the vault crypto (build with -DVAULT_SELFTEST).
// Runs only when no vault exists; cleans up after itself.
#pragma once

static void selftest() {
  if (!sdOk || exists() || SD.exists(OUTDIR) || SD.exists(DIR)) { Serial.println("VT skip (no card or a vault exists)"); return; }
  auto say = [](const char *what, bool ok) { Serial.printf("VT %-34s %s\n", what, ok ? "OK" : "FAIL"); };
  mkdirs(SD, "/vt_test");
  const uint32_t SZ = 200001;            // 3 pieces + an odd tail
  uint32_t crcIn = 0;
  File p = SD.open("/vt_test/plain.bin", "w");
  for (uint32_t i = 0; i < SZ; i += 4096) {
    uint32_t n = min((uint32_t)4096, SZ - i);
    esp_fill_random(buf, n);
    crcIn = crc32Fast(crcIn, buf, n);
    p.write(buf, n);
  }
  p.close();
  // password -> key file -> unlock
  mkdirs(SD, DIR);
  esp_fill_random(dataKey, 32);
  uint8_t keep[32];
  memcpy(keep, dataKey, 32);
  uint32_t t0 = millis();
  bool w = writeKeyFile("correct horse battery");
  Serial.printf("VT key file written in %lu ms (PBKDF2 calibrated)\n", (unsigned long)(millis() - t0));
  lock();
  t0 = millis();
  bool bad = tryUnlock("wrong password");
  say("wrong password refused", w && !bad && !unlocked);
  bool good = tryUnlock("correct horse battery");
  Serial.printf("VT unlock took %lu ms\n", (unsigned long)(millis() - t0));
  say("right password unlocks, same key", good && unlocked && !memcmp(keep, dataKey, 32));
  // encrypt the file (background job path), with read-back check
  jobs.clear(); jTotal = jDone = jFail = 0;
  addFiles("/vt_test/plain.bin", false);
  t0 = millis();
  while (!jobs.empty()) jobStep();
  Serial.printf("VT encrypt+check %lu ms\n", (unsigned long)(millis() - t0));
  say("encrypt job", jDone == 1 && jFail == 0);
  String qv;
  File d = SD.open(DIR);
  for (File f = d.openNextFile(); f; f = d.openNextFile()) { String n = baseName(f.name()); if (n.endsWith(".qv")) qv = n.substring(0, 16); f.close(); }
  d.close();
  // header: name and size come back, file size on card is as expected
  File f = SD.open(pathOf(qv), "r");
  uint8_t key[32], nonce[16];
  Meta m;
  bool h = f && readHeader(f, key, m, nonce);
  size_t onCard = f ? f.size() : 0;
  if (f) f.close();
  say("header: name + size", h && m.name == "plain.bin" && m.size == SZ);
  say("size on card = header + pieces + tags", onCard == HSZ + SZ + 16 * nChunks(SZ));
  // decrypt to /Unlocked and compare
  jobs.clear(); jTotal = jDone = jFail = 0;
  jobs.push_back({false, qv, false}); jTotal = 1;
  t0 = millis();
  while (!jobs.empty()) jobStep();
  Serial.printf("VT decrypt %lu ms\n", (unsigned long)(millis() - t0));
  uint32_t crcOut = 0;
  File o = SD.open("/Unlocked/plain.bin", "r");
  size_t got = 0;
  for (int n; o && (n = o.read(buf, 4096)) > 0;) { crcOut = crc32Fast(crcOut, buf, n); got += n; }
  if (o) o.close();
  say("decrypted copy identical", jDone == 1 && got == SZ && crcOut == crcIn);
  // rename keeps the content
  f = SD.open(pathOf(qv), "r+");
  readHeader(f, key, m, nonce);
  m.name = "renamed.bin";
  uint8_t hh[HSZ];
  makeHeader(hh, nonce, key, m);
  f.seek(0); f.write(hh, HSZ); f.close();
  f = SD.open(pathOf(qv), "r");
  Meta m2;
  say("rename", readHeader(f, key, m2) && m2.name == "renamed.bin" && m2.size == SZ);
  f.close();
  // tamper with one byte in the 2nd piece: decryption must refuse it
  f = SD.open(pathOf(qv), "r+");
  f.seek(HSZ + CH + 16 + 1000);
  int c = f.read();
  f.seek(HSZ + CH + 16 + 1000);
  f.write((uint8_t)(c ^ 1));
  f.close();
  SD.remove("/Unlocked/renamed.bin");
  jobs.clear(); jTotal = jDone = jFail = 0;
  jobs.push_back({false, qv, false}); jTotal = 1;
  while (!jobs.empty()) jobStep();
  say("tampered file refused", jFail == 1 && jDone == 0 && !SD.exists("/Unlocked/renamed.bin"));
  // wrong key (another vault) can't read the header
  lock();
  esp_fill_random(dataKey, 32);
  f = SD.open(pathOf(qv), "r");
  say("other key can't read the name", !readHeader(f, key, m2));
  f.close();
  // clean up: as if nothing happened
  lock();
  rmrf(&SD, DIR);
  rmrf(&SD, "/vt_test");
  rmrf(&SD, OUTDIR);
  jobs.clear(); jTotal = jDone = jFail = 0; jErr = "";
  Serial.printf("VT done, vault folder gone: %s, heap %lu\n", SD.exists(DIR) ? "NO" : "yes", (unsigned long)ESP.getFreeHeap());
}

