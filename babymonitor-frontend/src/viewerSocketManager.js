export const INITIAL_CAMERA_STATE = {
  camera: "offline",
  deviceId: null,
  memoryStatus: null,
  isConnected: false,
  isStreaming: false,
};

export const INITIAL_SENSOR_VALUES = {
  temperature: null,
  humidity: null,
};

const RECONNECT_DELAYS = [1000, 2000, 4000, 8000];

export function resolveViewerSocketUrl() {
  if (import.meta.env.VITE_VIEWER_WS_URL) {
    return import.meta.env.VITE_VIEWER_WS_URL;
  }

  const protocol = window.location.protocol === "https:" ? "wss:" : "ws:";
  return `${protocol}//${window.location.host}/ws/viewer`;
}

function toBinaryBlob(eventData) {
  if (eventData instanceof Blob) {
    return eventData;
  }

  if (eventData instanceof ArrayBuffer) {
    return new Blob([eventData], { type: "image/jpeg" });
  }

  if (ArrayBuffer.isView(eventData)) {
    return new Blob([eventData.buffer], { type: "image/jpeg" });
  }

  return null;
}

function buildCameraState(payload) {
  return {
    camera: payload.camera === "online" ? "online" : "offline",
    deviceId: payload["device-id"] ?? null,
    memoryStatus:
      typeof payload["memory-status"] === "number"
        ? payload["memory-status"]
        : null,
    isConnected: Boolean(payload["is-connected"]),
    isStreaming: Boolean(payload["is-streaming"]),
  };
}

export function createViewerSocketManager(handlers) {
  let socket = null;
  let reconnectTimer = null;
  let initialConnectTimer = null;
  let reconnectAttempt = 0;
  let shouldReconnect = true;
  let disposed = false;
  let wantsView = false;
  let joined = false;
  let viewerId = null;
  let frameUrl = null;
  let pageHideHandler = null;

  function emit(setter, value) {
    if (!disposed) {
      setter(value);
    }
  }

  function releaseFrameUrl() {
    if (frameUrl) {
      URL.revokeObjectURL(frameUrl);
      frameUrl = null;
    }
  }

  function clearFrame() {
    releaseFrameUrl();
    emit(handlers.setFrameUrl, null);
  }

  function replaceFrame(nextUrl) {
    const previousUrl = frameUrl;
    frameUrl = nextUrl;
    emit(handlers.setFrameUrl, nextUrl);

    if (previousUrl) {
      URL.revokeObjectURL(previousUrl);
    }
  }

  function resetTransientStreamState() {
    emit(handlers.setStreamLoading, false);
    clearFrame();
  }

  function resetSessionState() {
    joined = false;
    viewerId = null;
    emit(handlers.setJoined, false);
    emit(handlers.setViewerDeviceId, null);
    resetTransientStreamState();
  }

  function sendJson(payload) {
    if (!socket || socket.readyState !== WebSocket.OPEN) {
      return false;
    }

    socket.send(JSON.stringify(payload));
    return true;
  }

  function sendJoin() {
    return sendJson({
      type: "join",
      joined: "viewer",
    });
  }

  function sendExit() {
    if (!viewerId) {
      return false;
    }

    return sendJson({
      type: "exit",
      "device-id": viewerId,
      exit: "exit",
    });
  }

  function sendRequestView(nextViewerId = viewerId) {
    if (!nextViewerId) {
      return false;
    }

    return sendJson({
      type: "request-view",
      "device-id": nextViewerId,
    });
  }

  function sendEndView() {
    if (!viewerId) {
      return false;
    }

    return sendJson({
      type: "end-view",
      "device-id": viewerId,
    });
  }

  function handleJoinedMessage(payload) {
    joined = true;
    viewerId = payload["device-id"] ?? null;
    emit(handlers.setJoined, true);
    emit(handlers.setViewerDeviceId, viewerId);

    if (wantsView && viewerId) {
      sendRequestView(viewerId);
      emit(handlers.setStreamLoading, true);
    }
  }

  function handleDevicesStatusMessage(payload) {
    emit(handlers.setCameraState, buildCameraState(payload));
  }

  function handleLedButtonMessage(payload) {
    if (payload.state === "on") {
      emit(handlers.setRedLedEnabled, true);
      return true;
    }

    if (payload.state === "off") {
      emit(handlers.setRedLedEnabled, false);
      return true;
    }

    return false;
  }

  function handleSensorMessage(payload) {
    const temperature = Number.parseFloat(payload.temperature);
    const humidity = Number.parseFloat(payload.humidity);

    if (Number.isNaN(temperature) || Number.isNaN(humidity)) {
      return false;
    }

    emit(handlers.setSensorValues, {
      temperature,
      humidity,
    });

    return true;
  }

  function handleUnsupportedMessage() {
    emit(
      handlers.setError,
      "Received an unsupported websocket control message.",
    );
  }

  function handleInvalidJson() {
    emit(handlers.setError, "Received invalid JSON from the websocket server.");
  }

  function handleTextMessage(message) {
    let payload;

    try {
      payload = JSON.parse(message);
    } catch {
      handleInvalidJson();
      return;
    }

    if (handleSensorMessage(payload)) {
      return;
    }

    switch (payload.type) {
      case "joined":
        handleJoinedMessage(payload);
        return;
      case "devices-status":
        handleDevicesStatusMessage(payload);
        return;
      case "led_button":
        if (handleLedButtonMessage(payload)) {
          return;
        }
        break;
      default:
        break;
    }

    handleUnsupportedMessage();
  }

  function handleBinaryMessage(messageData) {
    if (!wantsView) {
      return;
    }

    const blob = toBinaryBlob(messageData);
    if (!blob) {
      return;
    }

    replaceFrame(URL.createObjectURL(blob));
    emit(handlers.setStreamLoading, false);
  }

  function handleOpen() {
    reconnectAttempt = 0;
    emit(handlers.setConnectionState, "connected");
    emit(handlers.setError, "");
    sendJoin();
  }

  function scheduleReconnect() {
    emit(handlers.setConnectionState, "reconnecting");
    const attemptIndex = Math.min(reconnectAttempt, RECONNECT_DELAYS.length - 1);
    const delay = RECONNECT_DELAYS[attemptIndex];
    reconnectAttempt += 1;
    reconnectTimer = window.setTimeout(() => {
      reconnectTimer = null;
      connect();
    }, delay);
  }

  function handleClose() {
    socket = null;
    resetSessionState();

    if (!shouldReconnect) {
      emit(handlers.setConnectionState, "disconnected");
      return;
    }

    scheduleReconnect();
  }

  function handleError() {
    emit(handlers.setError, "Websocket connection failed.");
    emit(handlers.setConnectionState, "error");
  }

  function handleMessage(event) {
    if (typeof event.data === "string") {
      handleTextMessage(event.data);
      return;
    }

    handleBinaryMessage(event.data);
  }

  function connect() {
    if (disposed) {
      return;
    }

    if (
      socket &&
      (socket.readyState === WebSocket.OPEN ||
        socket.readyState === WebSocket.CONNECTING)
    ) {
      return;
    }

    const nextState = reconnectAttempt > 0 ? "reconnecting" : "connecting";
    emit(handlers.setConnectionState, nextState);
    emit(handlers.setError, "");

    socket = new WebSocket(resolveViewerSocketUrl());
    socket.binaryType = "blob";
    socket.addEventListener("open", handleOpen);
    socket.addEventListener("message", handleMessage);
    socket.addEventListener("close", handleClose);
    socket.addEventListener("error", handleError);
  }

  function start() {
    disposed = false;
    shouldReconnect = true;
    initialConnectTimer = window.setTimeout(() => {
      initialConnectTimer = null;
      connect();
    }, 0);

    pageHideHandler = () => {
      sendExit();
    };

    window.addEventListener("pagehide", pageHideHandler);
  }

  function destroy() {
    shouldReconnect = false;
    disposed = true;

    if (pageHideHandler) {
      window.removeEventListener("pagehide", pageHideHandler);
      pageHideHandler = null;
    }

    if (initialConnectTimer) {
      window.clearTimeout(initialConnectTimer);
      initialConnectTimer = null;
    }

    if (reconnectTimer) {
      window.clearTimeout(reconnectTimer);
      reconnectTimer = null;
    }

    sendExit();

    if (socket) {
      socket.close();
      socket = null;
    }

    releaseFrameUrl();
  }

  function setViewEnabled(enabled) {
    wantsView = enabled;
    emit(handlers.setWantsView, enabled);

    if (!enabled) {
      emit(handlers.setStreamLoading, false);
      clearFrame();

      if (joined && viewerId) {
        sendEndView();
      }

      return;
    }

    if (joined && viewerId) {
      sendRequestView();
    }

    emit(handlers.setStreamLoading, true);
  }

  return {
    destroy,
    sendControlMessage: sendJson,
    setViewEnabled,
    start,
  };
}
