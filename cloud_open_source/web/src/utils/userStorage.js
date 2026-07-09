import { sampleFatLossSettings, sampleProfile } from "../data/sampleProfiles";

const PROFILE_KEY = "smart_plate_sample_profile";
const FAT_LOSS_KEY = "smart_plate_sample_fat_loss_settings";

function readJson(key, fallback) {
  try {
    const raw = localStorage.getItem(key);
    return raw ? JSON.parse(raw) : fallback;
  } catch (error) {
    console.warn(`Failed to read ${key} from localStorage.`, error);
    return fallback;
  }
}

function writeJson(key, value) {
  localStorage.setItem(key, JSON.stringify(value));
}

export function getProfile() {
  return readJson(PROFILE_KEY, sampleProfile);
}

export function saveProfile(profile) {
  const nextProfile = {
    ...profile,
    age: Number(profile.age) || 0,
    height: Number(profile.height) || 0,
    weight: Number(profile.weight) || 0,
  };
  writeJson(PROFILE_KEY, nextProfile);
  return nextProfile;
}

export function getFatLossSettings() {
  return readJson(FAT_LOSS_KEY, sampleFatLossSettings);
}

export function saveFatLossSettings(settings) {
  const nextSettings = {
    enabled: Boolean(settings.enabled),
    dailyTarget: Number(settings.dailyTarget) || sampleFatLossSettings.dailyTarget,
  };
  writeJson(FAT_LOSS_KEY, nextSettings);
  return nextSettings;
}

export function getBmi(profile) {
  const heightMeters = Number(profile.height) / 100;
  const weight = Number(profile.weight);
  if (!heightMeters || !weight) return 0;
  return Number((weight / (heightMeters * heightMeters)).toFixed(1));
}

export function getBmiLabel(bmi) {
  if (bmi < 18.5) return "偏瘦";
  if (bmi < 24) return "正常";
  if (bmi < 28) return "超重";
  return "肥胖";
}

export function getGoalTip(goal) {
  const tips = {
    减脂: "建议控制总热量，优先选择高蛋白、低油脂菜品。",
    维持: "建议保持规律餐次，关注主食、蛋白质和蔬菜比例。",
    增肌: "建议增加蛋白质摄入，并保证主食摄入。",
    控糖: "建议减少高糖、高精制碳水食物。",
    控盐: "建议控制钠盐摄入，优先选择清淡少油菜品。",
  };
  return tips[goal] || tips.维持;
}
