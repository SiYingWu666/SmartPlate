export const dishCatalog = [
  { name: "米饭", weight: 155, temperature: 62, calories: 214, confidence: 0.936 },
  { name: "土豆丝", weight: 110, temperature: 56, calories: 231, confidence: 0.918 },
  { name: "洋葱肉丝", weight: 38, temperature: 42, calories: 85, confidence: 0.907 },
  { name: "豆芽", weight: 30, temperature: 38, calories: 15, confidence: 0.921 },
  { name: "西兰花", weight: 138, temperature: 58, calories: 64, confidence: 0.924 },
  { name: "茄子", weight: 124, temperature: 60, calories: 177, confidence: 0.912 },
  { name: "西红柿炒蛋", weight: 120, temperature: 48, calories: 180, confidence: 0.924 },
  { name: "清炒青菜", weight: 95, temperature: 36, calories: 60, confidence: 0.912 },
  { name: "红烧肉", weight: 110, temperature: 58, calories: 337, confidence: 0.906 },
  { name: "青椒炒肉", weight: 118, temperature: 52.4, calories: 216, confidence: 0.887 },
  { name: "卤蛋", weight: 55, temperature: 42.8, calories: 88, confidence: 0.943 },
  { name: "玉米", weight: 109, temperature: 41.7, calories: 118, confidence: 0.932 },
  { name: "麻婆豆腐", weight: 124, temperature: 54.6, calories: 228, confidence: 0.905 },
];

export const currentMealItems = [
  { name: "米饭", weight: 155, temperature: 62, calories: 214, confidence: 0.936 },
  { name: "西兰花", weight: 138, temperature: 58, calories: 64, confidence: 0.924 },
  { name: "茄子", weight: 124, temperature: 60, calories: 177, confidence: 0.912 },
  { name: "土豆丝", weight: 110, temperature: 56, calories: 231, confidence: 0.918 },
];

const mealTemplates = [
  ["米饭", "西红柿炒蛋", "清炒青菜"],
  ["米饭", "青椒炒肉", "卤蛋", "清炒青菜"],
  ["玉米", "清炒青菜", "麻婆豆腐"],
  ["米饭", "红烧肉", "青椒炒肉", "豆芽"],
  ["米饭", "西红柿炒蛋", "卤蛋"],
  ["玉米", "青椒炒肉", "清炒青菜", "土豆丝"],
  ["米饭", "麻婆豆腐", "清炒青菜"],
  ["米饭", "西兰花", "茄子", "土豆丝"],
  ["米饭", "洋葱肉丝", "土豆丝", "豆芽"],
];

const mealTimes = [
  { hour: 12, minutes: [5, 12, 18, 25, 31, 38, 45, 52] },
  { hour: 18, minutes: [3, 10, 16, 23, 30, 36, 42, 49] },
];

export function buildRecord(items, date = new Date(), status) {
  const totalWeight = items.reduce((sum, item) => sum + item.weight, 0);
  const totalCalories = items.reduce((sum, item) => sum + item.calories, 0);
  const averageTemperature =
    items.reduce((sum, item) => sum + item.temperature, 0) / Math.max(items.length, 1);

  const roundedTemperature = Number(averageTemperature.toFixed(1));

  return {
    id: `meal-${date.getTime()}-${Math.random().toString(16).slice(2)}`,
    createdAt: date.toISOString(),
    items,
    totalWeight,
    totalCalories,
    averageTemperature: roundedTemperature,
    status: status ?? (roundedTemperature < 43 ? "温度偏低" : "已保存"),
  };
}

export function createSampleRecords() {
  const now = new Date();

  const todayLunch = buildRecord(
    [
      { name: "米饭", weight: 155, temperature: 62, calories: 214, confidence: 0.936 },
      { name: "西兰花", weight: 138, temperature: 58, calories: 64, confidence: 0.924 },
      { name: "茄子", weight: 124, temperature: 60, calories: 177, confidence: 0.912 },
      { name: "土豆丝", weight: 110, temperature: 56, calories: 231, confidence: 0.918 },
    ],
    new Date(now.getFullYear(), now.getMonth(), now.getDate(), 12, 18, 0, 0),
  );

  const generated = Array.from({ length: 29 }, (_, index) => {
    const recordIndex = index + 1;
    const names = mealTemplates[recordIndex % mealTemplates.length];
    const date = new Date(now);
    date.setDate(now.getDate() - recordIndex);
    const mealTime = mealTimes[recordIndex % mealTimes.length];
    date.setHours(mealTime.hour, mealTime.minutes[recordIndex % mealTime.minutes.length], 0, 0);

    const items = names.map((name, dishIndex) => {
      const source = dishCatalog.find((dish) => dish.name === name);
      const offset = recordIndex * 3 + dishIndex * 2;
      const portionBoost = names.length === 4 ? 1.05 : 1.12;

      return {
        ...source,
        weight: Math.round(Math.max(45, source.weight * portionBoost + ((offset % 5) - 2) * 8)),
        temperature: Number((source.temperature + ((offset % 4) - 1.5) * 1.2).toFixed(1)),
        calories: Math.round(Math.max(45, source.calories * portionBoost + ((offset % 5) - 2) * 18)),
        confidence: Number(Math.min(0.966, source.confidence + (dishIndex - 1) * 0.006).toFixed(3)),
      };
    });

    return buildRecord(items, date);
  });

  return [todayLunch, ...generated];
}
