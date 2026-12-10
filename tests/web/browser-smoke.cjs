/* Run with Playwright available and local Lab and fake_vigild servers running. SPDX-License-Identifier: MIT */
"use strict";

const assert = require("node:assert/strict");
const { chromium } = require("playwright");

async function smoke() {
  const labUrl = process.env.VIGIL_LAB_URL || "http://127.0.0.1:8765/";
  const dashboardUrl = process.env.VIGIL_FAKE_URL || "http://127.0.0.1:8099/";
  const browser = await chromium.launch({
    executablePath: process.env.CHROMIUM,
    args: ["--no-sandbox"]
  });
  const errors = [];
  try {
    const page = await browser.newPage({ viewport: { width: 1440, height: 1000 } });
    page.on("pageerror", error => errors.push(error.message));
    await page.goto(labUrl, { waitUntil: "networkidle" });
    await page.selectOption("#scenario", "2");
    await page.selectOption("#reader", "reconnect");
    assert.match(await page.locator("#reader-status").textContent(), /disconnected/);
    await page.locator("#position").press("End");
    assert.match(await page.locator("#reader-status").textContent(), /64 earlier events were overwritten/);
    assert.equal(await page.locator("#events tr").count(), 192);
    assert.match(await page.locator("#delivery").textContent(), /Reader received128/);
    if (process.env.VIGIL_LAB_SCREENSHOT) {
      await page.screenshot({path: process.env.VIGIL_LAB_SCREENSHOT, fullPage: true});
    }
    await page.selectOption("#reader", "slow");
    assert.match(await page.locator("#reader-status").textContent(), /no reported history gaps/);
    await page.selectOption("#scenario", "0");
    await page.locator("#position").press("End");
    assert.match(await page.locator("#beds").textContent(), /Online/);
    assert.match(await page.locator("#health").textContent(), /Frames rejected251/);
    await page.setViewportSize({ width: 390, height: 844 });
    assert.equal(await page.evaluate(() => document.documentElement.scrollWidth), 390);
    await page.locator("#play").click();
    await page.waitForFunction(() => Number(document.querySelector("#position").value) > 0);
    await page.locator("#play").click();
    const exported = await page.request.get(new URL("results.json", labUrl).href);
    assert.equal((await exported.json()).cases.length, 3);

    await page.goto(new URL("?clean=1", dashboardUrl).href);
    const setMode = async mode => {
      const result = await page.request.post(new URL("__mode/" + mode, dashboardUrl).href);
      assert.equal(result.status(), 200);
    };
    const waitForLabel = value => page.waitForFunction(text =>
      document.querySelector("#word").textContent === text, value, {timeout: 12000});
    await setMode("normal");
    await waitForLabel("Attention");
    await setMode("frozen");
    await waitForLabel("No live data");
    assert.match(await page.locator("#conn").textContent(), /historic/);
    await setMode("restart");
    await waitForLabel("Attention");
    await setMode("hang");
    await waitForLabel("No live data");
    await setMode("normal");
    await waitForLabel("Attention");
    assert.deepEqual(errors, []);
    console.log("Chromium: Lab rollover, link recovery, mobile layout and export; bedside freeze, hang and recovery");
  } finally {
    await browser.close();
  }
}
smoke().catch(error => { console.error(error); process.exitCode = 1; });
