import { useCallback, useEffect, useRef, useState } from "react";
import {
  createViewerSocketManager,
  INITIAL_CAMERA_STATE,
  INITIAL_SENSOR_VALUES,
} from "../viewerSocketManager.js";

export function useViewerSocket() {
  const managerRef = useRef(null);

  const [connectionState, setConnectionState] = useState("connecting");
  const [viewerDeviceId, setViewerDeviceId] = useState(null);
  const [redLedEnabled, setRedLedEnabled] = useState(false);
  const [joined, setJoined] = useState(false);
  const [cameraState, setCameraState] = useState(INITIAL_CAMERA_STATE);
  const [wantsView, setWantsView] = useState(false);
  const [streamLoading, setStreamLoading] = useState(false);
  const [frameUrl, setFrameUrl] = useState(null);
  const [sensorValues, setSensorValues] = useState(INITIAL_SENSOR_VALUES);
  const [error, setError] = useState("");

  useEffect(() => {
    const manager = createViewerSocketManager({
      setCameraState,
      setConnectionState,
      setError,
      setFrameUrl,
      setJoined,
      setRedLedEnabled,
      setSensorValues,
      setStreamLoading,
      setViewerDeviceId,
      setWantsView,
    });

    managerRef.current = manager;
    manager.start();

    return () => {
      manager.destroy();

      if (managerRef.current === manager) {
        managerRef.current = null;
      }
    };
  }, []);

  const sendControlMessage = useCallback((payload) => {
    return managerRef.current?.sendControlMessage(payload) ?? false;
  }, []);

  const setViewEnabled = useCallback((enabled) => {
    managerRef.current?.setViewEnabled(enabled);
  }, []);

  return {
    cameraState,
    canToggleStream: connectionState === "connected" || wantsView,
    connectionState,
    error,
    frameUrl,
    joined,
    redLedEnabled,
    sensorValues,
    sendControlMessage,
    setViewEnabled,
    streamLoading,
    viewerDeviceId,
    viewerReady: connectionState === "connected" && joined,
    wantsView,
  };
}
