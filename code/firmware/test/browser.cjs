// Browser-only smoke test. No board, accounts or live services needed.
const { chromium } = require("playwright-core");
const assert = require("node:assert/strict");
const fs = require("node:fs");
(async () => {
  const browser = await chromium.launch({ channel: "chrome", headless: true });
  try {
    const p = await browser.newPage({ viewport: { width: 390, height: 844 } });
    const errors = [];
    p.on("pageerror", (error) => errors.push(error.message));
    p.setDefaultTimeout(4000);
    let setup = true,
      voiceReady = false,
      searchReady = false,
      pending = false,
      saved,
      book = { notes: [], events: [] };
    await p.route("http://brick.local/**", (route) => {
      if (route.request().method() === "GET")
        return route.fulfill({ contentType: "text/html", body: fs.readFileSync("web/index.html") });
      const body = route.request().postDataJSON();
      assert.equal(route.request().headers()["x-brick"], "1");
      if (body.op === "status")
        return route.fulfill({
          json: { setup, new: setup, settings: {}, online: true, voiceReady, searchReady,
            voicePreview: voiceReady ? "voice1..." : undefined,
            searchPreview: searchReady ? "brave2..." : undefined,
            book, revision: 17 },
        });
      if (body.op === "save") saved = body;
      if (["book", "access", "export"].includes(body.op)) {
        pending = !pending;
        if (pending) return route.fulfill({ status: 202, body: "Tap to confirm" });
      }
      if (body.op === "access" && "key" in body) {
        if (voiceReady) assert.equal(body.key, "");
        voiceReady ||= body.key === "voice1-example";
        searchReady ||= body.search === "brave2-example";
      }
      if (body.op === "book") {
        assert.equal(body.revision, 17);
        book = body.book;
        return route.fulfill({ body: "18" });
      }
      if (body.op === "export") return route.fulfill({ json: book });
      return route.fulfill({ body: "Saved" });
    });
    async function open() {
      await p.goto("http://brick.local/");
      await p.click("#connect");
    }
    async function fits() {
      assert(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
    }
    let fail = true;
    await p.route("http://192.168.4.1/**", (route) => {
      if (route.request().method() === "GET")
        return route.fulfill({ contentType: "text/html", body: fs.readFileSync("web/index.html") });
      if (fail) return route.fulfill({ status: 401, body: "Login required" });
      return route.fulfill({ json: { setup: true, new: false } });
    });
    await p.goto("http://192.168.4.1/");
    assert.equal(await p.textContent("#connect"), "Continue");
    await p.click("#connect");
    await p.waitForSelector("#loginError");
    assert.equal(await p.textContent("#status"), "Try again");
    fail = false;
    await p.click("#connect");
    await p.waitForSelector("#setup");
    assert.equal(await p.locator("#first [name=password]").evaluate(el=>el.required), false);
    await open();
    await p.fill("#first [name=ssid]", "Test");
    await p.fill("#first [name=password]", "only-an-example");
    await p.click("#first button");
    await p.waitForSelector("#restart");
    setup = false;
    await open();
    await p.waitForSelector("#Home");
    await p.screenshot({ path: "/tmp/brick-phone.png" });
    for (const tab of ["Voice", "Access", "Notebook", "Home"]) {
      await p.click("#tab" + tab);
      await fits();
    }
    await p.click("#tabVoice");
    assert.equal(await p.locator("#provider").inputValue(), "gemini");
    assert.equal(await p.locator("#geminiTerms").isVisible(), true);
    assert.equal(await p.locator("#braveSearch").isVisible(), false);
    await p.selectOption("#provider", "groq");
    assert.match(await p.textContent("#searchStatus"), /search is off/);
    const voice = p.locator("#tokens [name=key]");
    const search = p.locator("#tokens [name=search]");
    for (const input of [voice, search]) {
      await input.fill(input === voice ? "voice1-example" : "brave2-example");
      await p.click("#tokens button");
      await p.waitForSelector("#restart");
      await open();
      await p.click("#tabVoice");
      assert.equal(await voice.inputValue(), "");
      assert.equal(await search.inputValue(), "");
      assert.equal(await voice.getAttribute("placeholder"), "voice1...");
      assert.equal(await search.getAttribute("placeholder"), input === search ? "brave2..." : null);
      await fits();
    }
    for (const [provider, name, url] of [
      ["gemini", "Gemini", "https://aistudio.google.com/apikey"],
      ["groq", "Groq", "https://console.groq.com/keys"],
      ["openai", "OpenAI", "https://platform.openai.com/api-keys"],
    ]) {
      await p.selectOption("#provider", provider);
      assert.equal(await p.locator("#groqTerms").isVisible(), provider === "groq");
      assert.equal(await p.locator("#geminiTerms").isVisible(), provider === "gemini");
      assert.equal(await p.locator("#braveSearch").isVisible(), provider !== "gemini");
      assert.equal(await p.getByRole("link", { name: new RegExp(name) }).getAttribute("href"), url);
      if (provider !== "gemini") {
        const brave = p.getByRole("link", { name: /Brave Search API key/ });
        assert.equal(await brave.getAttribute("href"), "https://api-dashboard.search.brave.com/app/keys");
        assert.equal(await brave.getAttribute("target"), "_blank");
      }
      await fits();
    }
    await p.selectOption("#provider", "groq");
    await p.click("#tabHome");
    await p.fill("#owner", "Alex");
    await p.click("#save");
    await p.waitForSelector("#savebar", { state: "hidden" });
    assert.equal(saved.owner, "Alex");
    await p.click("#tabNotebook");
    await p.click("#addNote");
    await p.fill("#notes input[type=text], #notes input:not([type])", "Test memory");
    await p.click("#save");
    await p.waitForSelector("#savebar", { state: "hidden" });
    assert.equal(book.notes[0].text, "Test memory");
    const download = p.waitForEvent("download");
    await p.click("#backup");
    const file = await (await download).path();
    await p.click("#notes button");
    await p.setInputFiles("#restore", file);
    await p.waitForSelector("#notes input");
    await p.setViewportSize({ width: 1100, height: 860 });
    await open();
    await p.waitForSelector("#Home");
    assert.match(await p.textContent("#searchStatus"), /Brave key saved/);
    await fits();
    await p.screenshot({ path: "/tmp/brick-desktop.png" });
    assert.deepEqual(errors, []);
    console.log("PASS setup, settings, phone layout, notebook save/export/restore, desktop");
  } finally {
    await browser.close();
  }
})();
