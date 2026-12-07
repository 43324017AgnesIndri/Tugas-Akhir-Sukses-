import { NextResponse } from "next/server";
import { getServerAuth } from "@/lib/auth-server";
import { DEVICE_ID, ONLINE_WITHIN_MS, q, queryRows } from "@/lib/influx";
import { cmdTopic, publishCommand } from "@/lib/mqtt";
import type { ActuatorKey, Mode } from "@/lib/types";
import { ACTUATORS, MODES } from "@/lib/utils";

interface StateRow {
  _field: string;
  _value: number | string | boolean;
  _time: string;
}

const MODE_KEYS: readonly string[] = MODES.map((mode) => mode.key);
const NAMA_AKTUATOR = Object.fromEntries(ACTUATORS.map((actuator) => [actuator.key, actuator.nama])) as Record<
  ActuatorKey,
  string
>;
const isActuator = (value: unknown): value is ActuatorKey => ACTUATORS.some((actuator) => actuator.key === value);
const isMode = (value: unknown): value is Mode => typeof value === "string" && MODE_KEYS.includes(value);
const pick = (rows: StateRow[], field: string) => rows.find((row) => row._field === field);

export async function POST(req: Request) {
  const auth = await getServerAuth();
  if (!auth) return NextResponse.json({ error: "Not logged in." }, { status: 401 });
  if (auth.role !== "admin") {
    return NextResponse.json({ error: "Only admins can control the device." }, { status: 403 });
  }

  const body = (await req.json().catch(() => null)) as {
    type?: unknown;
    value?: unknown;
    target?: unknown;
    state?: unknown;
  } | null;
  if (!body) return NextResponse.json({ error: "Request body must be valid JSON." }, { status: 400 });

  let topic: string;
  let payload: Record<string, unknown>;
  let aksi: string;
  let detail: string;

  if (body.type === "mode" && isMode(body.value)) {
    topic = cmdTopic("mode");
    payload = { mode: body.value, ts: Date.now() };
    aksi = "Control mode";
    detail = body.value;
  } else if (body.type === "actuator" && isActuator(body.target) && typeof body.state === "boolean") {
    topic = cmdTopic("actuator");
    payload = { target: body.target, state: body.state, ts: Date.now() };
    aksi = `${NAMA_AKTUATOR[body.target]} actuator`;
    detail = body.state ? "ON" : "OFF";
  } else {
    return NextResponse.json({ error: "Invalid command." }, { status: 400 });
  }

  let state: StateRow[];
  try {
    state = await queryRows<StateRow>((bucket) => `
      from(bucket: ${q(bucket)})
        |> range(start: -7d)
        |> filter(fn: (r) => r._measurement == "actuator_state" and r.device_id == ${q(DEVICE_ID)})
        |> last()
    `);
  } catch (error) {
    console.error("[api/control] device state:", error);
    return NextResponse.json(
      { error: "Unable to verify the device state. Check that Node-RED and InfluxDB are running." },
      { status: 502 }
    );
  }

  const modeRow = pick(state, "mode");
  const stateUpdatedMs = modeRow ? new Date(modeRow._time).getTime() : null;
  const currentMode = String(modeRow?._value ?? "").toUpperCase();
  const now = Date.now();
  if (
    stateUpdatedMs === null ||
    !Number.isFinite(stateUpdatedMs) ||
    now < stateUpdatedMs ||
    now - stateUpdatedMs >= ONLINE_WITHIN_MS ||
    !isMode(currentMode)
  ) {
    return NextResponse.json(
      { error: "The device is offline or has not reported its current control state. No command was sent." },
      { status: 409 }
    );
  }
  if (body.type === "actuator" && currentMode !== "MANUAL") {
    return NextResponse.json(
      { error: "Switch the device to MANUAL mode before controlling an actuator. No command was sent." },
      { status: 409 }
    );
  }

  try {
    await publishCommand(topic, payload);
  } catch (error) {
    const reason = error instanceof Error ? error.message : "Failed to send the command to the MQTT broker.";
    console.error("[api/control] MQTT:", reason);
    return NextResponse.json({ error: reason }, { status: 502 });
  }

  const { error } = await auth.supabase.from("control_logs").insert({
    device_id: DEVICE_ID,
    user_id: auth.user.id,
    aksi,
    detail,
  });
  if (error) console.error("[api/control] log:", error.message);

  return NextResponse.json({ ok: true });
}
