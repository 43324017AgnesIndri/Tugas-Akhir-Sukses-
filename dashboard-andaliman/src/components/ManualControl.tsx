"use client";

import { Hand } from "lucide-react";
import PanelHeading from "@/components/PanelHeading";
import type { ActuatorKey, Actuators } from "@/lib/types";
import { ACTUATORS } from "@/lib/utils";

interface Props {
  actuators: Actuators;
  kompresorMenunggu: boolean;
  hasState: boolean;
  enabled: boolean; // true hanya pada mode MANUAL
  awaitingDevice: boolean;
  onChange: (key: ActuatorKey, on: boolean) => void;
}

export default function ManualControl({
  actuators,
  kompresorMenunggu,
  hasState,
  enabled,
  awaitingDevice,
  onChange,
}: Props) {
  return (
    <div className="c">
      <PanelHeading icon={Hand}>Manual Control (Actuators)</PanelHeading>
      <div>
        {ACTUATORS.map((a) => (
          <div className="act" key={a.key}>
            <div>
              {a.nama}
              <div className="lbl">{a.ket}</div>
            </div>
            <div className="sw">
              <button type="button" className={hasState && actuators[a.key] ? "on" : ""} disabled={!enabled} onClick={() => onChange(a.key, true)}>
                ON
              </button>
              <button
                type="button"
                className={hasState && !actuators[a.key] && !(a.key === "kompresor" && kompresorMenunggu) ? "on" : ""}
                disabled={!enabled}
                onClick={() => onChange(a.key, false)}
              >
                OFF
              </button>
            </div>
          </div>
        ))}
      </div>
      <div className="note tone-wn">
        {awaitingDevice
          ? "Waiting for the ESP32 to confirm the previous control command."
          : `Manual control is available only when the ESP32 reports MANUAL mode and the latest relay status.${
              kompresorMenunggu
                ? " The compressor is waiting for its safety delay; the other relay outputs are not forced off."
                : ""
            }`}
      </div>
    </div>
  );
}
