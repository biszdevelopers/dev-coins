type RealtimeListener = (event: Record<string, unknown>) => void;

var listeners: RealtimeListener[] = [];
var socket: WebSocket | null = null;
var retryTimer = 0;
var stopped = false;

function dispatch(event: Record<string, unknown>): void {
  var index: number;
  for (index = 0; index < listeners.length; index += 1) {
    var listener = listeners[index];
    if (listener) {
      listener(event);
    }
  }
}

function connect(): void {
  if (stopped || typeof WebSocket === "undefined") {
    return;
  }
  var protocol = window.location.protocol === "https:" ? "wss:" : "ws:";
  socket = new WebSocket(protocol + "//" + window.location.host + "/api/v1/ws");
  socket.onmessage = function (message: MessageEvent) {
    try {
      var parsed = JSON.parse(String(message.data)) as Record<string, unknown>;
      if (parsed && parsed["type"] === "event") {
        dispatch(parsed);
      }
    } catch (error) {
      // Ignore malformed frames; the server remains authoritative.
    }
  };
  socket.onclose = function () {
    socket = null;
    if (!stopped) {
      window.clearTimeout(retryTimer);
      retryTimer = window.setTimeout(connect, 5000);
    }
  };
}

export function onRealtime(listener: RealtimeListener): void {
  listeners.push(listener);
}

export function startRealtime(): void {
  stopped = false;
  if (!socket) {
    connect();
  }
}

export function stopRealtime(): void {
  stopped = true;
  window.clearTimeout(retryTimer);
  if (socket) {
    socket.close();
    socket = null;
  }
}
