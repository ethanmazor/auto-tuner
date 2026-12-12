// Shared page behaviour: the "On this page" list, the current-page link, and Mermaid diagrams.

import mermaid from "https://cdn.jsdelivr.net/npm/mermaid@11/dist/mermaid.esm.min.mjs";

// ---------------------------------------------------------------- current page in the header
const page = location.pathname.split("/").pop() || "index.html";
for (const a of document.querySelectorAll(".site-nav a")) {
  if (a.getAttribute("href") === page) a.classList.add("current");
}

// ---------------------------------------------------------------- table of contents from the h2s
const toc = document.querySelector(".toc ol");
if (toc) {
  const links = [];
  for (const h of document.querySelectorAll("main h2")) {
    if (!h.id) {
      h.id = h.textContent.trim().toLowerCase().replace(/^\d+\s*/, "").replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "");
    }
    const li = document.createElement("li");
    const a = document.createElement("a");
    a.href = "#" + h.id;
    a.textContent = h.textContent.replace(/^(\d+)\s*/, "$1 · ");
    li.append(a);
    toc.append(li);
    links.push([h, a]);
  }
  const mark = () => {
    let current = links[0];
    for (const pair of links) {
      if (pair[0].getBoundingClientRect().top < 120) current = pair;
    }
    for (const [, a] of links) a.classList.toggle("active", current && a === current[1]);
  };
  document.addEventListener("scroll", mark, { passive: true });
  mark();
}

// ---------------------------------------------------------------- diagrams
const dark = matchMedia("(prefers-color-scheme: dark)").matches;
mermaid.initialize({
  startOnLoad: false,
  theme: "base",
  securityLevel: "strict",
  fontFamily: 'system-ui, -apple-system, "Segoe UI", Roboto, Arial, sans-serif',
  themeVariables: dark
    ? {
        darkMode: true,
        background: "#181b1e",
        primaryColor: "#1f2a2a",
        primaryBorderColor: "#3cc7b4",
        primaryTextColor: "#e5e5e1",
        secondaryColor: "#23272b",
        tertiaryColor: "#1d2125",
        lineColor: "#8a9096",
        textColor: "#e5e5e1",
        noteBkgColor: "#2d2415",
        noteTextColor: "#e5e5e1",
        noteBorderColor: "#e5a54b",
        fontSize: "14px",
      }
    : {
        background: "#ffffff",
        primaryColor: "#eef7f5",
        primaryBorderColor: "#0d7a6f",
        primaryTextColor: "#1c1e21",
        secondaryColor: "#f4f4f1",
        tertiaryColor: "#fafaf8",
        lineColor: "#6b7075",
        textColor: "#1c1e21",
        noteBkgColor: "#fdf3e1",
        noteTextColor: "#1c1e21",
        noteBorderColor: "#9a5b00",
        fontSize: "14px",
      },
  flowchart: { curve: "basis", padding: 12, htmlLabels: true },
  sequence: { mirrorActors: false, messageAlign: "center" },
});
mermaid.run({ querySelector: "pre.mermaid" });

// ---------------------------------------------------------------- code highlighting (code page only)
if (window.hljs) window.hljs.highlightAll();
