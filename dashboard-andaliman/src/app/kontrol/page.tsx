"use client";

import { BookOpen } from "lucide-react";
import AppShell from "@/components/AppShell";
import ActuatorStatus from "@/components/ActuatorStatus";
import ControlMode from "@/components/ControlMode";
import ManualControl from "@/components/ManualControl";
import PanelHeading from "@/components/PanelHeading";
import { useApi } from "@/hooks/useApi";
import { useControl } from "@/hooks/useControl";
import { useProfile } from "@/hooks/useProfile";
import type { DashboardData } from "@/lib/types";
import { ACTUATORS_OFF } from "@/lib/utils";

export default function KontrolPage() {
  const dash = useApi<DashboardData>("/api/dashboard", 5000);
  const { profile } = useProfile();
  const isAdmin = profile?.role === "admin";
  const d = dash.data;
  const ctl = useControl(
    d?.mode ?? null,
    d?.actuators ?? ACTUATORS_OFF,
    d?.kompresorMenunggu ?? false,
    d?.online ?? false,
    d?.stateUpdatedAt ?? null
  );

  return (
    <AppShell
      title="Control"
      subtitle="Operating mode and actuator controls"
      statusText={
        d
          ? d.online
            ? "Device online"
            : "Device offline"
          : "Loading data..."
      }
      online={d?.online}
    >
      {dash.error && (
        <div className="note tone-bd page-note">
          {dash.error}
        </div>
      )}

      {ctl.notice && (
        <div
          className={`note tone-${ctl.notice.ok ? "ok" : "bd"} page-note`}
        >
          {ctl.notice.text}
        </div>
      )}

      {profile && !isAdmin && (
        <div className="note tone-in page-note">
          Viewer accounts cannot change the mode or actuators.
        </div>
      )}

      <div className="grid g3">
        <ControlMode
          mode={ctl.mode}
          safeReason={d?.safeReason ?? null}
          onChange={ctl.setMode}
          readOnly={!isAdmin || ctl.busy || ctl.awaitingDevice || d?.online !== true || !d.hasActuatorState}
        />

        <ManualControl
          actuators={ctl.actuators}
          kompresorMenunggu={d?.kompresorMenunggu ?? false}
          hasState={d?.hasActuatorState ?? false}
          enabled={
            isAdmin &&
            !ctl.busy &&
            !ctl.awaitingDevice &&
            d?.online === true &&
            d.hasActuatorState &&
            d.mode === "MANUAL"
          }
          awaitingDevice={ctl.awaitingDevice}
          onChange={ctl.setActuator}
        />

        <ActuatorStatus
          mode={d?.mode ?? null}
          actuators={d?.actuators ?? ACTUATORS_OFF}
          kompresorMenunggu={d?.kompresorMenunggu ?? false}
          hasState={d?.hasActuatorState ?? false}
          title="Relay Output Status"
        />
      </div>

      <div className="c mode-explanation">
        <PanelHeading icon={BookOpen}>Mode Descriptions</PanelHeading>

        <p>
          The ESP32 reports relay output states; this does not verify that a
          connected load is physically operating. Relay wiring: K1 Mist maker,
          K2 Fan, K3 Buzzer, K4 Compressor. In
          MANUAL mode, each actuator is controlled independently. The compressor
          waits 30 seconds after startup or being switched off before it can
          turn on again. In AUTO mode, the buzzer can turn on automatically
          during an alarm; switch to MANUAL and turn it off to silence it. If
          SAFE is active because the sensor failed, the buzzer stops when the
          sensor recovers or after 120 seconds.
        </p>

        <div className="tw">
          <table className="mode-explanation-table">
            <thead>
              <tr>
                <th>Mode</th>
                <th>How it works</th>
              </tr>
            </thead>

            <tbody>
              <tr>
                <td>AUTO</td>
                <td>
                  The ESP32 controls the compressor, fan, and mist maker based on
                  the temperature and humidity thresholds. The buzzer sounds if
                  either reading stays outside its threshold for one minute.
                </td>
              </tr>

              <tr>
                <td>MANUAL</td>
                <td>
                  Admins can turn each actuator on or off directly from the
                  dashboard.
                </td>
              </tr>

              <tr>
                <td>SAFE</td>
                <td>
                  Outputs are disabled in user-selected SAFE mode. If five
                  sensor readings fail consecutively, the ESP32 enters
                  automatic SAFE mode; the buzzer may sound if the sensor fault
                  persists for one minute.
                </td>
              </tr>
            </tbody>
          </table>
        </div>
      </div>
    </AppShell>
  );
}