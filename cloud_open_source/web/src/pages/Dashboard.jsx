import {
  Activity,
  AlertTriangle,
  CheckCircle2,
  Flame,
  Salad,
  ShieldCheck,
  Target,
  ThermometerSun,
  Utensils,
} from "lucide-react";
import StatCard from "../components/StatCard";
import { getAllergyMatches, getGoalAdvice, summarizeFoodRecords } from "../data/sampleNutrition";

export default function Dashboard({ records, profile, fatLossSettings }) {
  const today = new Date().toDateString();
  const todayRecords = records.filter((record) => new Date(record.createdAt).toDateString() === today);
  const visibleRecords = todayRecords.length > 0 ? todayRecords : records.slice(0, 2);
  const summary = summarizeFoodRecords();
  const calories = summary.calories || visibleRecords.reduce((sum, record) => sum + record.totalCalories, 0);
  const dailyTarget = fatLossSettings.enabled ? fatLossSettings.dailyTarget : 2000;
  const targetProgress = Math.min(100, Math.round((calories / dailyTarget) * 100));
  const latest = records[0];
  const avgTemp =
    visibleRecords.reduce((sum, record) => sum + record.averageTemperature, 0) / Math.max(visibleRecords.length, 1);
  const tempStatus = avgTemp >= 42 ? "温度适宜" : "建议尽快食用";
  const protein = summary.protein || Math.round(calories * 0.18 / 4);
  const carbs = summary.carbs || Math.round(calories * 0.52 / 4);
  const fat = summary.fat || Math.round(calories * 0.3 / 9);
  const allergyMatches = getAllergyMatches(profile);
  const goalAdvice = getGoalAdvice(profile, summary);
  const highCalorieFoods = summary.foods.filter((food) => food.calories >= 250);

  return (
    <div className="flex flex-col gap-6">
      <section className="grid gap-4 md:grid-cols-2 xl:grid-cols-4">
        <StatCard title="今日总热量" value={calories} unit="kcal" helper="基于已保存餐盘记录估算" icon={Flame} tone="emerald" />
        <StatCard title="今日用餐次数" value={visibleRecords.length} unit="次" helper="已同步记录自动汇总" icon={Utensils} tone="cyan" />
        <StatCard title="营养估算" value={`${protein}/${carbs}/${fat}`} unit="g" helper="蛋白质 / 碳水 / 脂肪" icon={Salad} tone="blue" />
        <StatCard title="温度状态" value={tempStatus} helper={`${avgTemp.toFixed(1)}℃ 平均餐盘温度`} icon={ThermometerSun} tone="amber" />
      </section>

      <section className={allergyMatches.length ? "rounded-2xl border border-rose-200 bg-rose-50 p-6 shadow-soft" : "rounded-2xl border border-emerald-200 bg-emerald-50 p-6 shadow-soft"}>
        <div className="flex items-start gap-4">
          <div className={allergyMatches.length ? "rounded-2xl bg-rose-100 p-3 text-rose-700" : "rounded-2xl bg-emerald-100 p-3 text-emerald-700"}>
            {allergyMatches.length ? <AlertTriangle className="size-6" aria-hidden="true" /> : <ShieldCheck className="size-6" aria-hidden="true" />}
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

      <section className="grid gap-6 xl:grid-cols-[1.25fr_0.75fr]">
        <div className="panel p-6">
          <div className="flex flex-col gap-2 sm:flex-row sm:items-start sm:justify-between">
            <div>
              <p className="muted-label">个人记录</p>
              <h2 className="mt-2 text-2xl font-black text-slate-950">今日饮食目标</h2>
            </div>
            <div className="rounded-2xl bg-emerald-50 p-3 text-emerald-700">
              <Target className="size-5" aria-hidden="true" />
            </div>
          </div>

          <div className="mt-7 rounded-2xl bg-slate-50 p-5">
            <div className="flex flex-col gap-3 sm:flex-row sm:items-end sm:justify-between">
              <div>
                <p className="text-sm font-semibold text-slate-500">
                  {fatLossSettings.enabled ? "减脂模式进度" : "今日摄入进度"}
                </p>
                <p className="mt-2 text-4xl font-black text-slate-950">
                  {calories}
                  <span className="ml-2 text-base font-bold text-slate-500">/ {dailyTarget} kcal</span>
                </p>
              </div>
              <div className="text-left sm:text-right">
                <p className={`text-3xl font-black ${targetProgress >= 90 ? "text-amber-700" : "text-emerald-700"}`}>{targetProgress}%</p>
                <p className="text-sm font-semibold text-slate-500">目标完成度</p>
              </div>
            </div>
            <div className="mt-5 h-3 rounded-full bg-white">
              <div
                className={`h-3 rounded-full transition-all duration-500 ${
                  targetProgress >= 90 ? "bg-gradient-to-r from-amber-400 to-rose-500" : "bg-gradient-to-r from-emerald-500 to-cyan-500"
                }`}
                style={{ width: `${targetProgress}%` }}
              />
            </div>
            <p className={`mt-4 text-sm font-bold ${targetProgress >= 90 ? "text-amber-700" : "text-emerald-700"}`}>
              {targetProgress >= 90 ? "今日摄入已接近或超过目标，晚餐建议选择低油低碳水食物。" : "当前摄入控制良好，可继续保持。"}
            </p>
          </div>

          <div className="mt-5 grid gap-3 md:grid-cols-3">
            <PersonalTip title="餐次节奏" value={`${visibleRecords.length} 次记录`} helper="保持规律用餐" />
            <PersonalTip title="营养结构" value={`${protein}/${carbs}/${fat}g`} helper="蛋白质 / 碳水 / 脂肪" />
            <PersonalTip title="食物温度" value={tempStatus} helper={`${avgTemp.toFixed(1)}℃ 平均温度`} />
          </div>
        </div>

        <div className="panel p-6">
          <div className="flex items-center gap-3">
            <div className="rounded-2xl bg-cyan-50 p-3 text-cyan-700">
              <Activity className="size-5" aria-hidden="true" />
            </div>
            <div>
              <p className="muted-label">最近记录</p>
              <h2 className="text-xl font-black text-slate-950">最近一次用餐记录</h2>
            </div>
          </div>

          {latest ? (
            <div className="mt-6 flex flex-col gap-4">
              <div className="rounded-2xl bg-slate-50 p-4">
                <p className="text-sm font-semibold text-slate-500">
                  {new Date(latest.createdAt).toLocaleString("zh-CN", { hour12: false })}
                </p>
                <p className="mt-2 text-2xl font-black text-slate-950">{latest.totalCalories} kcal</p>
              </div>
              <div className="flex flex-wrap gap-2">
                {latest.items.map((item) => (
                  <span key={item.name} className="rounded-full bg-emerald-100 px-3 py-1 text-sm font-bold text-emerald-700">
                    {item.name}
                  </span>
                ))}
              </div>
              <div className="grid grid-cols-2 gap-3 text-sm">
                <Info label="总重量" value={`${latest.totalWeight}g`} />
                <Info label="平均温度" value={`${latest.averageTemperature}℃`} />
              </div>
            </div>
          ) : null}
        </div>
      </section>

      <section className="grid gap-6 xl:grid-cols-[1fr_0.85fr]">
        <div className="panel p-6">
          <p className="muted-label">今日个性化建议</p>
          <h2 className="mt-2 text-2xl font-black text-slate-950">{profile.nickname} 的饮食建议</h2>
          <p className="mt-4 rounded-2xl bg-emerald-50 p-4 text-base font-bold leading-7 text-emerald-800">{goalAdvice}</p>
        </div>
        <div className="panel p-6">
          <p className="muted-label">菜品关注</p>
          <h2 className="mt-2 text-2xl font-black text-slate-950">高热量菜品提示</h2>
          <div className="mt-4 flex flex-wrap gap-2">
            {highCalorieFoods.length ? (
              highCalorieFoods.map((food) => (
                <span key={food.name} className="rounded-full bg-amber-100 px-3 py-1 text-sm font-black text-amber-700">
                  {food.name} {food.calories}kcal
                </span>
              ))
            ) : (
              <span className="text-sm font-semibold text-slate-500">当前餐盘热量分布平稳</span>
            )}
          </div>
        </div>
      </section>
    </div>
  );
}

function PersonalTip({ title, value, helper }) {
  return (
    <div className="rounded-2xl border border-slate-100 bg-white p-4 transition duration-200 hover:-translate-y-0.5 hover:border-emerald-200 hover:bg-emerald-50/50">
      <CheckCircle2 className="mb-3 size-5 text-emerald-600" aria-hidden="true" />
      <p className="text-xs font-semibold text-slate-500">{title}</p>
      <p className="mt-1 text-base font-black text-slate-950">{value}</p>
      <p className="mt-1 text-xs font-semibold text-slate-500">{helper}</p>
    </div>
  );
}

function Info({ label, value }) {
  return (
    <div className="rounded-xl border border-slate-100 p-3">
      <p className="text-xs font-semibold text-slate-500">{label}</p>
      <p className="mt-1 font-black text-slate-900">{value}</p>
    </div>
  );
}
