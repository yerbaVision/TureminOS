// The current app, unchanged, shown in a frame. It keeps its own connection (Web Serial
// locally, WebSocket on the board); the simulator does not drive it.
const SKINS = [];
SKINS.push({
  id: "classic", name: "Classic", by: "current app",
  render: () => {
    const onBoard = location.protocol === "http:" && location.hostname && !["localhost", "127.0.0.1"].includes(location.hostname);
    return `<iframe class="classic-frame" src="${onBoard ? "/" : "index.html"}" title="Classic UI"></iframe>`;
  },
});
