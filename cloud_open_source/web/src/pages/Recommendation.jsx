import { AlertTriangle, CheckCircle2, Flame, Leaf, Utensils } from "lucide-react";
import { getAllergyMatches, getGoalAdvice, lowCalorieFoods, sampleFoodRecords, summarizeFoodRecords } from "../data/sampleNutrition";

export default function Recommendation({ profile, fatLossSettings }) {
  const summary = summarizeFoodRecords();
  const allergyMatches = getAllergyMatches(profile);
  const goalAdvice = getGoalAdvice(profile, summary);
  const highCalorieFoods = summary.foods.filter((food) => food.calories >= 250);
  const progress = Math.min(100, Math.round((summary.calories / fatLossSettings.dailyTarget) * 100));

  return (
    <div className="flex flex-col gap-6">
      <section className={allergyMatches.length ? "rounded-2xl border border-rose-200 bg-rose-50 p-6 shadow-soft" : "rounded-2xl border border-emerald-200 bg-emerald-50 p-6 shadow-soft"}>
        <div className="flex items-start gap-4">
          <div className={allergyMatches.length ? "rounded-2xl bg-rose-100 p-3 text-rose-700" : "rounded-2xl bg-emerald-100 p-3 text-emerald-700"}>
            {allergyMatches.length ? <AlertTriangle className="size-6" aria-hidden="true" /> : <CheckCircle2 className="size-6" aria-hidden="true" />}
          </div>
          <div>
            <p className="text-sm font-black text-slate-600">过敏风险提醒</p>
            <h2 className={allergyMatches.length ? "mt-1 text-2xl font-black text-rose-700" : "mt-1 text-2xl font-black text-emerald-700"}>
              {allergyMatches.length ? "检测到需关注的过敏原" : "当前餐盘未检测到已记录过敏原"}
            </h2>
            {allergyMatches.length ? (
              <div className="mt-3 flex flex-col gap-2">
                {allergyMatches.map((match) => (
                  <p key={`${match.meal}-${match.foodName}-${match.allergen}`} className="text-sm font-bold text-rose-700">
                    检测到可能含有【{match.allergen}】的菜品：{match.foodName}，请谨慎食用。
                  </p>
                ))}
              </div>
            ) : (
              <p className="mt-3 text-sm font-semibold text-emerald-700">当前餐盘未检测到已记录过敏原。</p>
            )}
          </div>
        </div>
      </section>

      <section className="grid gap-4 md:grid-cols-4">
        <Metric title="今日总热量" value={summary.calories} unit="kcal" icon={Flame} />
        <Metric title="蛋白质" value={summary.protein} unit="g" icon={Utensils} />
        <Metric title="脂肪" value={summary.fat} unit="g" icon={Leaf} />
        <Metric title="碳水" value={summary.carbs} unit="g" icon={Utensils} />
      </section>

      <section className="grid gap-6 xl:grid-cols-[1fr_0.85fr]">
        <div className="panel p-6">
          <p className="muted-label">个性化建议</p>
          <h2 className="mt-2 text-2xl font-black text-slate-950">今日饮食建议</h2>
          <p className="mt-4 rounded-2xl bg-emerald-50 p-4 text-base font-bold leading-7 text-emerald-800">{goalAdvice}</p>

          {fatLossSettings.enabled ? (
            <div className="mt-5 rounded-2xl bg-slate-50 p-5">
              <div className="flex items-end justify-between gap-4">
                <div>
                  <p className="text-sm font-bold text-slate-500">减脂模式进度</p>
                  <p className="mt-1 text-3xl font-black text-slate-950">
                    {summary.calories}
                    <span className="text-base text-slate-500"> / {fatLossSettings.dailyTarget} kcal</span>
                  </p>
                </div>
                <p className="text-3xl font-black text-emerald-700">{progress}%</p>
              </div>
              <div className="mt-4 h-3 rounded-full bg-white">
                <div
                  className={`h-3 rounded-full ${progress >= 90 ? "bg-gradient-to-r from-amber-400 to-rose-500" : "bg-gradient-to-r from-emerald-500 to-cyan-500"}`}
                  style={{ width: `${progress}%` }}
                />
              </div>
              <p className={`mt-4 text-sm font-bold ${progress >= 90 ? "text-amber-700" : "text-emerald-700"}`}>
                {progress >= 90 ? "今日摄入已接近或超过目标，晚餐建议选择低油低碳水食物。" : "当前摄入控制良好，可继续保持。"}
              </p>
            </div>
          ) : null}

          <div className="mt-5 grid gap-3 md:grid-cols-2">
            <FoodList title="推荐低热量菜品" items={lowCalorieFoods} tone="emerald" />
            <FoodList title="高热量菜品提示" items={highCalorieFoods.map((food) => `${food.name} ${food.calories}kcal`)} tone="amber" />
          </div>
        </div>

        <div className="panel overflow-hidden">
          <div className="border-b border-slate-100 p-6">
            <p className="muted-label">餐次记录</p>
            <h2 className="mt-2 text-2xl font-black text-slate-950">每餐记录列表</h2>
          </div>
          <div className="divide-y divide-slate-100">
            {sampleFoodRecords.map((record) => (
              <div key={record.meal} className="p-6">
                <p className="text-sm font-black text-slate-500">{record.meal}</p>
                <div className="mt-3 flex flex-col gap-3">
                  {record.foods.map((food) => (
                    <div key={`${record.meal}-${food.name}`} className="flex items-center justify-between gap-4 rounded-2xl bg-slate-50 px-4 py-3">
                      <div>
                        <p className="font-black text-slate-950">{food.name}</p>
                        <p className="text-xs font-semibold text-slate-500">{food.weight}g · 蛋白质 {food.protein}g · 碳水 {food.carbs}g</p>
                      </div>
                      <p className="font-black text-emerald-700">{food.calories}kcal</p>
                    </div>
                  ))}
                </div>
              </div>
            ))}
          </div>
        </div>
      </section>
    </div>
  );
}

function Metric({ title, value, unit, icon: Icon }) {
  return (
    <article className="panel p-5">
      <Icon className="mb-4 size-5 text-emerald-700" aria-hidden="true" />
      <p className="muted-label">{title}</p>
      <p className="mt-2 text-3xl font-black text-slate-950">
        {value}
        <span className="ml-1 text-sm font-bold text-slate-500">{unit}</span>
      </p>
    </article>
  );
}

function FoodList({ title, items, tone }) {
  const classes = tone === "amber" ? "bg-amber-50 text-amber-700" : "bg-emerald-50 text-emerald-700";
  return (
    <div className="rounded-2xl border border-slate-100 p-4">
      <p className="font-black text-slate-950">{title}</p>
      <div className="mt-3 flex flex-wrap gap-2">
        {items.length ? (
          items.map((item) => (
            <span key={item} className={`rounded-full px-3 py-1 text-xs font-black ${classes}`}>
              {item}
            </span>
          ))
        ) : (
          <span className="text-sm font-semibold text-slate-500">暂无需要关注的菜品</span>
        )}
      </div>
    </div>
  );
}
