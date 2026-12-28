// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Exercise the real generated DOM with the browser and driver on the Pages runner.
import assert from "node:assert/strict";
import { setTimeout as delay } from "node:timers/promises";

const driver = "http://127.0.0.1:9515/session";
let session = "";

async function command(path, body) {
    const response = await fetch(driver + session + path, {
        method: body ? "POST" : "DELETE",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(body),
        signal: AbortSignal.timeout(15000)
    });
    const { value } = await response.json();
    assert.ok(response.ok, value?.message);
    return value;
}

function evaluate(fn, ...args) {
    return command("/execute/sync", { script: `return (${fn})(...arguments)`, args });
}

async function waitFor(condition) {
    for (let attempt = 0; attempt < 60; ++attempt) {
        if (await evaluate(condition)) return;
        await delay(50);
    }
    assert.fail(`Navigation did not settle: ${condition}`);
}

function measure() {
    const doc = document.querySelector("#doc-content").getBoundingClientRect();
    const counts = [];
    for (const id of ["nav-tree", "page-nav-contents"]) {
        const panel = document.getElementById(id);
        const box = panel.getBoundingClientRect();
        const width = panel.clientWidth;
        if (!width) {
            counts.push(0);
            continue;
        }
        if (width < 180 || panel.scrollWidth > width + 1 ||
            (id === "nav-tree" ? box.right > doc.left + 1 : box.left < doc.right - 1)) {
            throw Error(`${id} is collapsed, overflowing or covering the document at ${innerWidth}px`);
        }
        if (panel.querySelector("a a")) throw Error(`Nested link in ${id}`);
        let previous = -Infinity;
        let count = 0;
        for (const link of panel.querySelectorAll(".label > a, .item > a[href^='#']")) {
            if (!link.getClientRects().length) continue;
            const item = link.closest(".item");
            const row = item.getBoundingClientRect();
            const text = document.createRange();
            text.selectNodeContents(link);
            const bounds = text.getBoundingClientRect();
            const marker = item.querySelector("a .arrowhead");
            if (marker) {
                const button = marker.closest("a");
                const icon = marker.getBoundingClientRect();
                const line = text.getClientRects()[0];
                if (!button.hasAttribute("aria-expanded") || button.offsetHeight < 24 ||
                    Math.abs((icon.top + icon.bottom - line.top - line.bottom) / 2) > 3) {
                    throw Error(`Misaligned disclosure for ${link.textContent.trim()}`);
                }
            }
            if (bounds.top < row.top - 1 || bounds.bottom > row.bottom + 1 ||
                bounds.top < previous - 1 || bounds.left < box.left - 1 || bounds.right > box.right + 1) {
                throw Error(`${id} label outside row at ${innerWidth}px: ${link.textContent.trim()} ` +
                    JSON.stringify({ row, bounds, previous, box }));
            }
            previous = bounds.bottom;
            ++count;
        }
        counts.push(count);
    }
    return counts;
}

async function resize(width) {
    await command("/window/rect", { width, height: 820 });
    await waitFor(() => document.querySelector("#doc-content").clientHeight > 0);
    const counts = await evaluate(measure);
    assert.deepEqual(counts.map(Boolean), [width > 768, width > 1152]);
    console.log(`${width}px: ${counts.join(" / ")} project and outline links`);
    return counts;
}

try {
    const browser = await command("", { capabilities: { alwaysMatch: {
        browserName: "chrome", "goog:chromeOptions": { args: ["--headless", "--window-size=1440,820"] }
    } } });
    session = "/" + browser.sessionId;
    const api = new URL("../build/pages/api/", import.meta.url);
    // Doxygen versions encode capital letters differently in class filenames.
    await command("/url", { url: new URL("annotated.html", api).href });
    const database = await evaluate(() => Array.from(document.links)
        .find(link => link.textContent.trim() === "Database")?.getAttribute("href"));
    assert.match(database, /^class[a-zA-Z0-9_]+\.html$/);
    for (const name of ["book_storage.html", "performance.html", database]) {
        console.log(name);
        await command("/url", { url: new URL(name, api).href });
        await waitFor(() => document.querySelector("#nav-tree .selected") &&
                            document.querySelector("#page-nav .item > a"));
        const initial = await resize(1440);
        if (name !== "book_storage.html") continue;

        // Open a chapter, then its first nested branch. Wait for Doxygen's
        // height animation to finish before checking every rendered line.
        const toggle = () => document.querySelector("#nav-tree .selected > a[aria-expanded]").click();
        await evaluate(toggle);
        // The text in a sliding list already has rectangles while its parent
        // still clips it. Inspect the live dimensions of each opened list.
        const expandedLists = () => {
            const lists = document.querySelectorAll("#nav-tree .selected + ul, #nav-tree .selected + ul ul");
            return lists.length > 0 && Array.from(lists).every(list =>
                list.clientHeight > 0 && list.clientHeight >= list.scrollHeight - 1 &&
                !list.style.height && getComputedStyle(list).overflowY !== "hidden");
        };
        await waitFor(expandedLists);
        await evaluate(() => document.querySelector("#nav-tree .selected + ul a[aria-expanded=false]").click());
        await waitFor(() => document.querySelector("#nav-tree .selected + ul a[aria-expanded=true]") &&
            document.querySelector("#nav-tree .selected + ul ul > li"));
        await waitFor(expandedLists);
        const expanded = await resize(1153);
        assert.ok(expanded[0] > initial[0] && expanded[1] > 10);
        for (const width of [1152, 769, 768, 390]) await resize(width);
        assert.deepEqual(await resize(1440), expanded);
        await evaluate(toggle);
        await waitFor(() => !document.querySelector("#nav-tree .selected + ul").offsetHeight);
        assert.deepEqual(await resize(1440), initial);
        await evaluate(() => document.querySelector("#page-nav a[href='#book_storage_catalog']").click());
        await waitFor(() => document.querySelector("#doc-content").scrollTop > 0);
    }
} finally {
    if (session) await command("");
}
