export const sampleFoodRecords = [
  {
    date: "2026-07-09",
    meal: "午餐",
    foods: [
      { name: "米饭", weight: 155, calories: 214, protein: 4, fat: 0.5, carbs: 38.9, allergens: [] },
      { name: "西兰花", weight: 138, calories: 64, protein: 4.6, fat: 0.6, carbs: 6, allergens: [] },
      { name: "茄子", weight: 124, calories: 177, protein: 1.4, fat: 12.5, carbs: 7, allergens: [] },
      { name: "土豆丝", weight: 110, calories: 231, protein: 2.6, fat: 7.5, carbs: 22.9, allergens: [] },
    ],
  },
  {
    date: "2026-05-30",
    meal: "早餐",
    foods: [
      { name: "玉米", weight: 110, calories: 118, protein: 4, fat: 1, carbs: 26, allergens: [] },
      { name: "牛奶", weight: 250, calories: 155, protein: 8, fat: 8, carbs: 12, allergens: ["牛奶"] },
    ],
  },
];

export const lowCalorieFoods = ["清炒青菜", "西兰花", "玉米", "番茄豆腐汤"];

export function summarizeFoodRecords(records = sampleFoodRecords) {
  return records.reduce(
    (summary, record) => {
      record.foods.forEach((food) => {
        summary.calories += food.calories;
        summary.protein += food.protein;
        summary.fat += food.fat;
        summary.carbs += food.carbs;
        summary.foods.push({ ...food, meal: record.meal });
      });
      return summary;
    },
    { calories: 0, protein: 0, fat: 0, carbs: 0, foods: [] },
  );
}

export function getAllergyMatches(profile, records = sampleFoodRecords) {
  const allergens = profile?.allergens || [];
  if (allergens.length === 0) return [];

  return records.flatMap((record) =>
    record.foods.flatMap((food) => {
      const matched = food.allergens.filter((allergen) => allergens.includes(allergen));
      return matched.map((allergen) => ({ allergen, foodName: food.name, meal: record.meal }));
    }),
  );
}

export function getGoalAdvice(profile, summary) {
  const goal = profile?.goal || "维持";

  if (goal === "减脂") {
    return summary.calories >= 1500
      ? "今日热量偏高，建议减少油脂和主食摄入，晚餐优先选择蔬菜、瘦肉和汤类。"
      : "当前摄入控制良好，可继续保持高蛋白、少油的餐盘结构。";
  }

  if (goal === "增肌") {
    return summary.protein < 65
      ? "今日蛋白质仍有提升空间，可增加瘦肉、蛋类或豆制品。"
      : "蛋白质摄入表现不错，注意搭配足量主食支持训练恢复。";
  }

  if (goal === "控糖") {
    return summary.carbs > 90
      ? "主食和碳水摄入偏多，建议控制米饭、面食和含糖饮品。"
      : "碳水摄入较平稳，可继续选择低糖、高纤维菜品。";
  }

  if (goal === "控盐") {
    return "当前账号已记录高血压控盐需求，建议优先选择清淡少油菜品，减少腌制、高盐调味和重口味菜品摄入。";
  }

  return "今日餐盘结构较均衡，建议保持规律用餐并关注蔬菜和蛋白质比例。";
}
