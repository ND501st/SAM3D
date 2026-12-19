// Optional browser check. Run with Playwright and a local Chrome installation.
// node tools/review/smoke.cjs "build/review/Pannonia Review.html" build/nato.samlog
const {chromium} = require("playwright");
const assert = require("node:assert/strict");
const {pathToFileURL} = require("node:url");

async function run() {
  const [html, extra] = process.argv.slice(2);
  if (!html) throw Error("Supply a built viewer containing at least one recording");
  const browser = await chromium.launch({channel:"chrome", headless:true});
  try {
    const page = await browser.newPage({viewport:{width:1360, height:840}});
    const errors = [];
    page.on("pageerror", e => errors.push(e.message));
    page.on("console", e => {if (e.type() === "error") errors.push(e.text())});
    await page.goto(pathToFileURL(html).href);
    await page.waitForFunction(() => $("intro").hidden);
    const total = await page.locator("#runs option").count();
    assert(total > 0);
    for (let i=0; i<total; ++i) {
      await page.selectOption("#runs", String(i));
      await page.waitForFunction(() => $("intro").hidden);
      const meta = await page.evaluate(() => {
        const losses = log.events.filter(e => e[2] === "kills" && e[3].startsWith("tail/"));
        return {mode:log.m[5], count:losses.length, events:log.events.length,
                unique:new Set(losses.map(e => e[3])).size, start:log.start, end:log.end};
      });
      console.log(i+1, meta.mode, meta.events, "events", meta.count, "Pannonian campaign aircraft losses");
      assert.equal(meta.count, meta.unique);
      const position = await page.evaluate(() => [cx,cy,z,now]);
      await page.uncheck("#mix");
      await page.click('[data-view="signals"]');
      assert.deepEqual(await page.evaluate(() => [cx,cy,z,now]), position);
      assert(await page.evaluate(() => matches.every(e => signals.has(e[2]))));
      const link = await page.evaluate(() => matches.find(e=>e[11]?.[0][1]!=null &&
        (e[11][1][1]!=null || e[11][2][1]!=null)));
      if (link) {
        await page.evaluate(e => showEvent(log.events.find(x=>x[1]===e[1] && x[4]===e[4])), link);
        assert(await page.evaluate(() => hits.some(hit=>hit.signal)));
        assert((await page.locator("#summary").innerText()).includes(link[11][0][0]));
      }
      await page.click('[data-view="ground"]');
      await page.check("#mix");
      await page.click('[data-view="air"]');
      assert(await page.evaluate(() => views.size===2 && new Set(matches).size===matches.length));
      await page.click('[data-view="all"]');
      await page.click('[data-tab="events"]');
      await page.click("#layers");
      await page.locator("#filters").getByText("Hide events",{exact:true}).click();
      assert.equal(await page.evaluate(() => matches.length), 0);
      await page.locator("#filters").getByText("Reset",{exact:true}).click();
      await page.click("#layers");
      assert.equal(await page.evaluate(() => matches.length), meta.events);
      await page.locator("#time").click({position:{x:2,y:16}});
      await page.click("#next");
      await page.click("#prev");
      await page.locator("#time").hover();
      await page.mouse.wheel(0,-150);
      await page.locator("#map").hover();
      await page.mouse.wheel(0,-180);
      await page.click("#fit");
      if (meta.count) {
        await page.click('[data-tab="losses"]');
        await page.selectOption("#scope","fleet");
        assert.equal(await page.evaluate(() => matches.length), meta.count);
        await page.locator(".row").first().click();
        assert(await page.evaluate(() => selected.startsWith("tail/") && focusEvent[1]===now));
        await page.getByText("‹ Back to losses",{exact:true}).click();
      }
      if (meta.end > meta.start) {
        await page.evaluate(()=>seek(log.end));
        await page.click("#reverse");
        await page.waitForFunction(()=>now<log.end);
        await page.keyboard.press("Space");
        assert.equal(await page.evaluate(()=>playbackFrame), null);
        await page.click("#play");
        await page.click("#play");
      }
    }
    if (extra) {
      await page.setInputFiles("#file", extra);
      await page.waitForFunction(() => $("intro").hidden);
      assert.equal(await page.locator("#runs option").count(), total+1);
    }
    assert.deepEqual(errors, []);
  } finally {
    await browser.close();
  }
}
run().catch(e=>{console.error(e);process.exitCode=1});
