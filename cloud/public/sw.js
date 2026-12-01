self.addEventListener("install", () => self.skipWaiting());
self.addEventListener("activate", (event) =>
  event.waitUntil(self.clients.claim()),
);
self.addEventListener("push", (event) => {
  let data = {};
  try {
    data = event.data.json();
  } catch {}
  event.waitUntil(
    self.registration.showNotification(data.title || "Tamagotchi", {
      body: data.body || "Il tuo cucciolo ti aspetta",
      icon: "/tamagotchi/icon-192.png",
      badge: "/tamagotchi/icon-192.png",
      tag: "tamagotchi-care",
      data: { url: "/tamagotchi/game.html" },
    }),
  );
});
self.addEventListener("notificationclick", (event) => {
  event.notification.close();
  event.waitUntil(self.clients.openWindow("/tamagotchi/game.html"));
});
