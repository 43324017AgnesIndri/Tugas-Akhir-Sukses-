import type { Thresholds } from "./types";

type FieldKey = keyof Thresholds;
type ThresholdFormValues = Record<FieldKey, string>;

export const THRESHOLD_LIMITS = {
  temperatureMinExclusive: -40,
  temperatureMaxExclusive: 85,
  humidityMinInclusive: 0,
  humidityMaxInclusive: 100,
} as const;

export const THRESHOLD_RANGE_ERRORS = {
  temperature: "Invalid temperature range. The lower limit must be less than the upper limit.",
  humidity: "Invalid humidity range. The lower limit must be less than the upper limit.",
} as const;

export const THRESHOLD_LIMIT_ERRORS = {
  temperature: "Temperature thresholds must be above -40 °C and below 85 °C.",
  humidity: "Humidity thresholds must be between 0% and 100%.",
} as const;

export function validateTemperatureThresholds(tmin: number, tmax: number): string | null {
  if (tmin >= tmax) return THRESHOLD_RANGE_ERRORS.temperature;
  if (
    tmin <= THRESHOLD_LIMITS.temperatureMinExclusive ||
    tmax >= THRESHOLD_LIMITS.temperatureMaxExclusive
  ) {
    return THRESHOLD_LIMIT_ERRORS.temperature;
  }
  return null;
}

export function validateHumidityThresholds(hmin: number, hmax: number): string | null {
  if (hmin >= hmax) return THRESHOLD_RANGE_ERRORS.humidity;
  if (
    hmin < THRESHOLD_LIMITS.humidityMinInclusive ||
    hmax > THRESHOLD_LIMITS.humidityMaxInclusive
  ) {
    return THRESHOLD_LIMIT_ERRORS.humidity;
  }
  return null;
}

export function validateThresholdValues(values: Thresholds) {
  return {
    temperatureError: validateTemperatureThresholds(values.tmin, values.tmax),
    humidityError: validateHumidityThresholds(values.hmin, values.hmax),
  };
}

export interface ThresholdFormValidation {
  values: Thresholds | null;
  invalidFields: Partial<Record<FieldKey, boolean>>;
  temperatureError: string | null;
  humidityError: string | null;
}

const parseValue = (value: string): number | null => {
  const normalized = value.trim().replace(",", ".");
  if (!normalized) return null;
  const parsed = Number(normalized);
  return Number.isFinite(parsed) ? parsed : null;
};

export function validateThresholdForm(form: ThresholdFormValues): ThresholdFormValidation {
  const tmin = parseValue(form.tmin);
  const tmax = parseValue(form.tmax);
  const hmin = parseValue(form.hmin);
  const hmax = parseValue(form.hmax);
  const temperatureMissing = tmin === null || tmax === null;
  const humidityMissing = hmin === null || hmax === null;
  const temperatureErrorFromValues =
    tmin !== null && tmax !== null ? validateTemperatureThresholds(tmin, tmax) : null;
  const humidityErrorFromValues =
    hmin !== null && hmax !== null ? validateHumidityThresholds(hmin, hmax) : null;
  const temperatureError = temperatureMissing
    ? "Enter valid numbers for both temperature limits."
    : temperatureErrorFromValues;
  const humidityError = humidityMissing
    ? "Enter valid numbers for both humidity limits."
    : humidityErrorFromValues;

  const invalidFields: Partial<Record<FieldKey, boolean>> = {};
  if (
    tmin === null ||
    temperatureErrorFromValues === THRESHOLD_RANGE_ERRORS.temperature ||
    (tmin !== null && tmin <= THRESHOLD_LIMITS.temperatureMinExclusive)
  ) {
    invalidFields.tmin = true;
  }
  if (
    tmax === null ||
    temperatureErrorFromValues === THRESHOLD_RANGE_ERRORS.temperature ||
    (tmax !== null && tmax >= THRESHOLD_LIMITS.temperatureMaxExclusive)
  ) {
    invalidFields.tmax = true;
  }
  if (
    hmin === null ||
    humidityErrorFromValues === THRESHOLD_RANGE_ERRORS.humidity ||
    (hmin !== null && hmin < THRESHOLD_LIMITS.humidityMinInclusive)
  ) {
    invalidFields.hmin = true;
  }
  if (
    hmax === null ||
    humidityErrorFromValues === THRESHOLD_RANGE_ERRORS.humidity ||
    (hmax !== null && hmax > THRESHOLD_LIMITS.humidityMaxInclusive)
  ) {
    invalidFields.hmax = true;
  }

  const validation = { invalidFields, temperatureError, humidityError };
  if (
    temperatureError ||
    humidityError ||
    tmin === null ||
    tmax === null ||
    hmin === null ||
    hmax === null
  ) {
    return { values: null, ...validation };
  }

  return { values: { tmin, tmax, hmin, hmax }, ...validation };
}
