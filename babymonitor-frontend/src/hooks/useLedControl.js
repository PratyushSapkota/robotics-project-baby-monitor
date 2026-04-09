import { useState } from "react";

function buildRedLedMessage(enabled) {
  void enabled;
  return {
    type: "VIn",
    VInType: "led",
    pin: "red-led",
    status: enabled ? "on" : "off",
  };
}

function buildRGBMessage(channel, value) {
  void channel;
  void value;
  return {
    type: "VIn",
    VInType: "rgb-led",
    channel: channel[0],
    value: value,
  };
}

function buildFakeTemperatureToggleMessage(enabled) {
  void enabled;

  // Replace this placeholder with the exact websocket message your backend expects.
  return {
    type: "fake-temp",
    value: enabled ? "true" : "false",
  };
}

function clampChannelValue(value) {
  const parsedValue = Number(value);

  if (Number.isNaN(parsedValue)) {
    return 0;
  }

  return Math.min(255, Math.max(0, Math.round(parsedValue)));
}

export function useLedControl({ canSend, sendMessage, remoteRedEnabled }) {
  const [redEnabled, setRedEnabled] = useState(false);
  const [redValue, setRedValue] = useState(0);
  const [greenValue, setGreenValue] = useState(0);
  const [blueValue, setBlueValue] = useState(0);
  const [fakeTemperatureEnabled, setFakeTemperatureEnabled] = useState(false);
  const effectiveRedEnabled =
    typeof remoteRedEnabled === "boolean" ? remoteRedEnabled : redEnabled;

  const setRgbValue = (channel, value) => {
    const nextValue = clampChannelValue(value);

    if (channel === "red") {
      setRedValue(nextValue);
    }

    if (channel === "green") {
      setGreenValue(nextValue);
    }

    if (channel === "blue") {
      setBlueValue(nextValue);
    }

    return nextValue;
  };

  const toggleRed = () => {
    const nextValue = !effectiveRedEnabled;
    setRedEnabled(nextValue);

    const message = buildRedLedMessage(nextValue);
    if (canSend && message) {
      sendMessage(message);
    }
  };

  const commitRgb = (channel, value) => {
    const nextValue = setRgbValue(channel, value);
    const message = buildRGBMessage(channel, nextValue);
    if (canSend && message) {
      sendMessage(message);
    }
  };

  const toggleFakeTemperature = () => {
    const nextValue = !fakeTemperatureEnabled;
    setFakeTemperatureEnabled(nextValue);

    const message = buildFakeTemperatureToggleMessage(nextValue);
    if (canSend && message) {
      sendMessage(message);
    }
  };

  return {
    canToggle: canSend,
    fakeTemperatureEnabled,
    redEnabled: effectiveRedEnabled,
    redValue,
    greenValue,
    blueValue,
    toggleRed,
    toggleFakeTemperature,
    setRgbValue,
    commitRgb,
  };
}
