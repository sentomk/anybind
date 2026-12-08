import { defineConfig } from "vitepress";

export default defineConfig({
  base: "/anybind/",
  title: "anybind",
  description:
    "Modern C++ bindings for every Node-API runtime. Bind to any runtime, but never return any.",
  cleanUrls: true,
  lastUpdated: true,

  themeConfig: {
    search: {
      provider: "local",
    },

    nav: [
      { text: "Guide", link: "/guide/getting-started", activeMatch: "/guide/" },
      {
        text: "Reference",
        link: "/reference/types",
        activeMatch: "/reference/",
      },
      {
        text: "Migrating",
        link: "/migrating/node-addon-api",
        activeMatch: "/migrating/",
      },
      { text: "Packages", link: "/packages/", activeMatch: "/packages/" },
      { text: "Examples", link: "/examples/", activeMatch: "/examples/" },
      {
        text: "Project",
        activeMatch: "/project/",
        items: [
          { text: "Roadmap", link: "/project/roadmap" },
          { text: "Contributing", link: "/project/contributing" },
        ],
      },
    ],

    sidebar: [
      {
        text: "Guide",
        items: [
          { text: "Getting Started", link: "/guide/getting-started" },
          { text: "Functions", link: "/guide/functions" },
          { text: "Classes", link: "/guide/classes" },
          { text: "Enums and Structs", link: "/guide/enums-and-structs" },
          { text: "Ownership and Lifetime", link: "/guide/ownership" },
          { text: "Binary Data", link: "/guide/binary-data" },
          { text: "Async Work and Threads", link: "/guide/async" },
          { text: "JavaScript Values and Callbacks", link: "/guide/js-values" },
          { text: "Errors", link: "/guide/errors" },
          { text: "TypeScript Declarations", link: "/guide/typescript" },
        ],
      },
      {
        text: "Reference",
        items: [
          { text: "Type Conversions", link: "/reference/types" },
          { text: "CMake", link: "/reference/cmake" },
        ],
      },
      {
        text: "Migrating",
        items: [
          { text: "From node-addon-api", link: "/migrating/node-addon-api" },
        ],
      },
      {
        text: "Packages",
        items: [
          { text: "Overview", link: "/packages/" },
          { text: "@anybind/quickjs", link: "/packages/quickjs" },
          { text: "@anybind/lexbor", link: "/packages/lexbor" },
          { text: "@anybind/zxing", link: "/packages/zxing" },
        ],
      },
      {
        text: "Examples",
        items: [
          { text: "Overview", link: "/examples/" },
          { text: "md4c (Markdown)", link: "/examples/md4c" },
          { text: "RE2 (Regular Expressions)", link: "/examples/re2" },
          { text: "zstd (Compression)", link: "/examples/zstd" },
        ],
      },
      {
        text: "Project",
        items: [
          { text: "Roadmap", link: "/project/roadmap" },
          { text: "Contributing", link: "/project/contributing" },
        ],
      },
    ],

    outline: {
      level: [2, 3],
    },

    editLink: {
      pattern: "https://github.com/sentomk/anybind/edit/main/docs/:path",
      text: "Edit this page on GitHub",
    },

    socialLinks: [
      { icon: "github", link: "https://github.com/sentomk/anybind" },
    ],

    footer: {
      message: "Released under the MIT License.",
      copyright: "anybind contributors",
    },
  },
});
