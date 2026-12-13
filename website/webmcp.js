if (document.modelContext?.registerTool) {
  function modDetails(card) {
    return {
      id: card.dataset.mod,
      name: card.querySelector("h2").textContent.trim(),
      description: card.querySelector(".mod-description").textContent.trim(),
      installation: card.querySelector(".mod-installation").textContent.trim(),
      downloadUrl: card.querySelector("a[download]").href,
    };
  }

  function catalog() {
    return Array.from(document.querySelectorAll("[data-mod]"), modDetails);
  }

  const registration = Promise.all([
    document.modelContext.registerTool({
      name: "list_mods",
      description: "List the Sims 1 mods on this site with their descriptions and ZIP links.",
      inputSchema: { type: "object", properties: {}, additionalProperties: false },
      annotations: { readOnlyHint: true },
      execute() {
        return { mods: catalog() };
      },
    }),
    document.modelContext.registerTool({
      name: "get_mod",
      description: "Get installation instructions and the ZIP link for one Sims 1 mod.",
      inputSchema: {
        type: "object",
        properties: {
          id: { type: "string", description: "Mod ID returned by list_mods." },
        },
        required: ["id"],
        additionalProperties: false,
      },
      annotations: { readOnlyHint: true },
      execute({ id }) {
        return catalog().find((mod) => mod.id === id) ?? { error: "Mod not found. Use list_mods to find its ID." };
      },
    }),
  ]);
  document.modelContext.waitForToolsUntil?.(registration);
  registration.catch((error) => console.warn("Could not register the site's WebMCP tools.", error));
}
