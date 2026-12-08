"use client";

import { useCallback, useEffect, useState } from "react";
import { sendJson } from "@/lib/client";
import type { ActuatorKey, Actuators, Mode } from "@/lib/types";

export interface ControlNotice {
  ok: boolean;
  text: string;
}

type ControlTarget =
  | { type: "mode"; value: Mode }
  | { type: "actuator"; target: ActuatorKey; state: boolean };
type PendingControl = ControlTarget & { requestedAt: number };

function statusMatches(
  pending: PendingControl,
  serverMode: Mode | null,
  serverActuators: Actuators,
  kompresorMenunggu: boolean
): boolean {
  if (pending.type === "mode") return serverMode === pending.value;
  if (pending.target !== "kompresor") return serverActuators[pending.target] === pending.state;
  return pending.state
    ? serverActuators.kompresor || kompresorMenunggu
    : !serverActuators.kompresor && !kompresorMenunggu;
}

export function useControl(
  serverMode: Mode | null,
  serverActuators: Actuators,
  kompresorMenunggu: boolean,
  online: boolean,
  stateUpdatedAt: string | null
) {
  const [busy, setBusy] = useState(false);
  const [notice, setNotice] = useState<ControlNotice | null>(null);
  const [pending, setPending] = useState<PendingControl | null>(null);
  const stateUpdatedMs = stateUpdatedAt ? Date.parse(stateUpdatedAt) : NaN;
  const pendingConfirmed =
    pending !== null &&
    Number.isFinite(stateUpdatedMs) &&
    stateUpdatedMs >= pending.requestedAt &&
    statusMatches(pending, serverMode, serverActuators, kompresorMenunggu);

  useEffect(() => {
    if (!pending || !pendingConfirmed) return;

    const timer = window.setTimeout(() => {
      setPending((current) => (current === pending ? null : current));
      setNotice({
        ok: true,
        text:
          pending.type === "actuator" &&
          pending.target === "kompresor" &&
          pending.state &&
          kompresorMenunggu
            ? "Fresh ESP32 status confirms the compressor request. It is waiting for its safety delay."
            : "Fresh ESP32 status confirms the requested relay output state.",
      });
    }, 0);

    return () => window.clearTimeout(timer);
  }, [pending, pendingConfirmed, kompresorMenunggu]);

  useEffect(() => {
    if (!pending || pendingConfirmed) return;

    const timer = window.setTimeout(() => {
      setNotice({
        ok: false,
        text: "No fresh ESP32 status confirmed this command. Check the device connection, control mode, and relay wiring.",
      });
      setPending((current) => (current === pending ? null : current));
    }, Math.max(0, pending.requestedAt + 20000 - Date.now()));

    return () => window.clearTimeout(timer);
  }, [pending, pendingConfirmed]);

  const send = useCallback(
    async (body: object, expected: ControlTarget): Promise<boolean> => {
      const requestedAt = Date.now();
      setBusy(true);
      const r = await sendJson("POST", "/api/control", body);
      setBusy(false);
      if (r.ok) {
        setPending({ ...expected, requestedAt });
        setNotice({
          ok: true,
          text: online
            ? "Command accepted by the broker. Waiting for a fresh ESP32 status report."
            : "Command accepted by the broker. Waiting for the ESP32 to reconnect and report status.",
        });
      } else {
        setNotice({ ok: false, text: r.error ?? "Failed to send command." });
      }
      return r.ok;
    },
    [online]
  );

  const setMode = useCallback(
    async (m: Mode) => {
      await send({ type: "mode", value: m }, { type: "mode", value: m });
    },
    [send]
  );

  const setActuator = useCallback(
    async (key: ActuatorKey, on: boolean) => {
      await send(
        { type: "actuator", target: key, state: on },
        { type: "actuator", target: key, state: on }
      );
    },
    [send]
  );

  return {
    mode: serverMode,
    actuators: serverActuators,
    busy,
    awaitingDevice: pending !== null,
    notice,
    setMode,
    setActuator,
  };
}
