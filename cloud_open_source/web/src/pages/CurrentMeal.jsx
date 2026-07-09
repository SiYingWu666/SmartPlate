import { Cpu, Flame, Sparkles, Thermometer } from "lucide-react";
import { useEffect, useMemo, useState } from "react";
import SaveButton from "../components/SaveButton";
import { buildRecord, currentMealItems } from "../data/sampleMeals";

const currentMealNutrition = [
  { name: "米饭", weight: 155, protein: 4.0, fat: 0.5, carb: 38.9, calories: 214, temperatureStatus: "温度适宜" },
  { name: "西兰花", weight: 138, protein: 4.6, fat: 0.6, carb: 6.0, calories: 64, temperatureStatus: "温度适宜" },
  { name: "茄子", weight: 124, protein: 1.4, fat: 12.5, carb: 7.0, calories: 177, temperatureStatus: "温度适宜" },
  { name: "土豆丝", weight: 110, protein: 2.6, fat: 7.5, carb: 22.9, calories: 231, temperatureStatus: "温度适宜" },
];

function firstValue(...values) {
  return values.find((value) => value !== undefined && value !== null);
}

function getTemperatureStatus(temperature) {
  if (temperature === undefined || temperature === null || Number.isNaN(Number(temperature))) return "待确认";
  return Number(temperature) < 43 ? "温度偏低" : "温度适宜";
}

function normalizeTitanRecord(record) {
  return (record?.slots || []).map((slot, index) => {
    const foodName = slot.food_name || `Slot ${slot.slot ?? index + 1}`;
    const nutrition = currentMealNutrition.find((item) => item.name === foodName);
    const weight = Number(firstValue(slot.consumed_g, slot.weight_g, slot.weight_before_g, 0));
    const calories = Number(firstValue(slot.consumed_kcal, slot.calories, 0));
    const temperature = Number(firstValue(slot.temp_before_c, slot.temperature_c, 0));

    return {
      name: foodName,
      weight,
      protein: nutrition?.protein ?? null,
      fat: nutrition?.fat ?? null,
      carb: nutrition?.carb ?? null,
      calories,
      temperature,
      confidence: 0.95,
      temperatureStatus: getTemperatureStatus(temperature),
      weightBefore: firstValue(slot.weight_before_g, slot.weight_g),
      weightAfter: firstValue(slot.weight_after_g),
      consumedWeight: firstValue(slot.consumed_g, slot.weight_g),
      consumedCalories: firstValue(slot.consumed_kcal, slot.calories),
      tempBefore: firstValue(slot.temp_before_c, slot.temperature_c),
      tempAfter: firstValue(slot.temp_after_c),
    };
  });
}

function formatNumber(value, digits = 1) {
  return value === null || value === undefined ? "-" : Number(value).toFixed(digits);
}

export default function CurrentMeal({ onSaveRecord, saveState, setSaveState }) {
  const [remoteRecord, setRemoteRecord] = useState(null);
  const [receivedAt, setReceivedAt] = useState(null);
  const [foodFeedback, setFoodFeedback] = useState({
    feedbackCode: "NONE",
    message: "无明显饮食风险",
    matched: [],
  });

  useEffect(() => {
    let cancelled = false;

    async function loadLatest() {
      try {
        const res = await fetch("/api/latest", { cache: "no-store" });
        if (!res.ok) return;
        const data = await res.json();
        if (!cancelled && data.ok && data.record?.slots?.length) {
          setRemoteRecord(data.record);
          setReceivedAt(data.received_at);
          setFoodFeedback({
            feedbackCode: data.feedback_code || "NONE",
            message: data.message || "无明显饮食风险",
            matched: data.matched || [],
          });
        }
      } catch {
        // 用 Vite 单独预览时没有 Flask API，保持页面内置餐盘数据。
      }
    }

    loadLatest();
    const timer = window.setInterval(loadLatest, 2000);
    return () => {
      cancelled = true;
      window.clearInterval(timer);
    };
  }, []);

  const displayedItems = useMemo(() => {
    if (remoteRecord?.slots?.length) return normalizeTitanRecord(remoteRecord);
    return currentMealNutrition.map((item, index) => ({
      ...item,
      temperature: currentMealItems[index]?.temperature ?? 0,
      confidence: currentMealItems[index]?.confidence ?? 0.9,
      weightBefore: item.weight,
      weightAfter: "-",
      consumedWeight: item.weight,
      consumedCalories: item.calories,
      tempBefore: currentMealItems[index]?.temperature ?? "-",
      tempAfter: "-",
    }));
  }, [remoteRecord]);

  const recordItems = displayedItems.map((item) => ({
    name: item.name,
    weight: Number(item.consumedWeight === "-" ? item.weight : item.consumedWeight) || 0,
    temperature: Number(item.tempBefore === "-" ? item.temperature : item.tempBefore) || 0,
    calories: Number(item.consumedCalories === "-" ? item.calories : item.consumedCalories) || 0,
    confidence: item.confidence,
  }));

  const totalCalories = recordItems.reduce((sum, item) => sum + item.calories, 0);
  const avgTemperature =
    recordItems.reduce((sum, item) => sum + item.temperature, 0) / Math.max(recordItems.length, 1);
  const nutritionTotal = displayedItems.reduce(
    (sum, item) => ({
      weight: sum.weight + item.weight,
      protein: sum.protein + (item.protein ?? 0),
      fat: sum.fat + (item.fat ?? 0),
      carb: sum.carb + (item.carb ?? 0),
      calories: sum.calories + item.calories,
    }),
    { weight: 0, protein: 0, fat: 0, carb: 0, calories: 0 },
  );

  function handleSave() {
    setSaveState("saving");
    window.setTimeout(() => {
      onSaveRecord(buildRecord(recordItems, new Date()));
      setSaveState("saved");
      window.setTimeout(() => setSaveState("idle"), 2200);
    }, 1000);
  }

  return (
    <div className="flex flex-col gap-6">
      <section className="grid gap-4 lg:grid-cols-[1fr_1fr_1fr_1.2fr]">
        <SummaryCard icon={Cpu} label="识别菜品" value={`${displayedItems.length} 道`} helper={receivedAt ? `最近同步 ${receivedAt}` : "边缘模型实时推理"} />
        <SummaryCard icon={Flame} label="本餐总热量" value={`${totalCalories} kcal`} helper="按菜品分项汇总" />
        <SummaryCard
          icon={Thermometer}
          label="平均温度"
          value={`${avgTemperature.toFixed(1)}℃`}
          helper={avgTemperature < 43 ? "当前温度偏低" : "适宜食用温区"}
        />
        <div className="panel flex flex-col justify-between gap-5 p-5">
          <div>
            <p className="muted-label">设备同步</p>
            <h2 className="mt-2 text-xl font-black text-slate-950">餐盘端用餐记录同步</h2>
            <p className="mt-2 text-sm leading-6 text-slate-500">
              点击后会将本次识别、称重、测温和热量计算结果写入历史饮食记录。
            </p>
          </div>
          <SaveButton state={saveState} onClick={handleSave} />
        </div>
      </section>

      <section className="grid gap-6 xl:grid-cols-[minmax(0,1.9fr)_minmax(320px,0.9fr)]">
        <div className="panel overflow-hidden">
          <div className="border-b border-slate-100 p-6">
            <p className="muted-label">当前用餐</p>
            <h2 className="mt-2 text-2xl font-black text-slate-950">本次菜品营养汇总</h2>
          </div>
          <div className="overflow-x-auto">
            <table className="min-w-full text-left text-sm">
              <thead className="bg-emerald-50 text-xs uppercase tracking-[0.08em] text-emerald-800">
                <tr>
                  <th className="px-5 py-4 font-black">菜品</th>
                  <th className="px-5 py-4 font-black">重量</th>
                  <th className="px-5 py-4 font-black">蛋白质</th>
                  <th className="px-5 py-4 font-black">脂肪</th>
                  <th className="px-5 py-4 font-black">碳水</th>
                  <th className="px-5 py-4 font-black">热量</th>
                  <th className="px-5 py-4 font-black">温度状态</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-100">
                {displayedItems.map((item) => (
                  <tr key={item.name} className="transition hover:bg-emerald-50/50">
                    <td className="whitespace-nowrap px-5 py-4 text-base font-black text-slate-950">{item.name}</td>
                    <td className="whitespace-nowrap px-5 py-4 font-bold text-slate-700">{item.weight}g</td>
                    <td className="whitespace-nowrap px-5 py-4 font-bold text-slate-700">{formatNumber(item.protein)}g</td>
                    <td className="whitespace-nowrap px-5 py-4 font-bold text-slate-700">{formatNumber(item.fat)}g</td>
                    <td className="whitespace-nowrap px-5 py-4 font-bold text-slate-700">{formatNumber(item.carb)}g</td>
                    <td className="whitespace-nowrap px-5 py-4 font-black text-emerald-700">{item.calories}kcal</td>
                    <td className="whitespace-nowrap px-5 py-4">
                      <span className={item.temperatureStatus === "温度偏低" ? "status-warn" : "status-ok"}>
                        {item.temperatureStatus}
                      </span>
                    </td>
                  </tr>
                ))}
                <tr className="bg-slate-950 text-white">
                  <td className="whitespace-nowrap px-5 py-4 text-base font-black">合计</td>
                  <td className="whitespace-nowrap px-5 py-4 font-black">{nutritionTotal.weight}g</td>
                  <td className="whitespace-nowrap px-5 py-4 font-black">{nutritionTotal.protein.toFixed(1)}g</td>
                  <td className="whitespace-nowrap px-5 py-4 font-black">{nutritionTotal.fat.toFixed(1)}g</td>
                  <td className="whitespace-nowrap px-5 py-4 font-black">{nutritionTotal.carb.toFixed(1)}g</td>
                  <td className="whitespace-nowrap px-5 py-4 font-black text-emerald-200">{nutritionTotal.calories}kcal</td>
                  <td className="whitespace-nowrap px-5 py-4 font-black text-cyan-100">已汇总</td>
                </tr>
              </tbody>
            </table>
          </div>
        </div>

        <aside className="panel p-6">
          <div className="flex items-start justify-between gap-4">
            <div>
              <p className="muted-label">AI Advice</p>
              <h2 className="mt-2 text-2xl font-black leading-tight text-slate-950">AI 个性化饮食建议</h2>
            </div>
            <div className="rounded-2xl bg-cyan-50 p-3 text-cyan-700">
              <Sparkles className="size-5" aria-hidden="true" />
            </div>
          </div>

          <FoodFeedbackCard feedback={foodFeedback} />

          <div className="mt-5 flex flex-col gap-4">
            <AdviceBlock
              title="本次评价"
              body="本餐餐前总热量 1012kcal，餐后剩余 326kcal，实际摄入约 686kcal。米饭和土豆丝提供主要碳水，西兰花补充膳食纤维，整体温度处于适宜区间。"
            />
            <AdviceBlock
              title="个性化建议"
              body="按照老张当前的高血压控盐需求，本餐建议继续保持少盐调味。当前餐盘未包含已记录的洋葱过敏原，可以优先保留西兰花等清淡蔬菜搭配。"
            />
            <AdviceBlock
              title="后续提醒"
              body="本餐碳水占比较高，晚餐可适当减少主食和土豆类摄入，增加鱼肉、豆制品等优质蛋白。"
            />
          </div>

          <div className="mt-5 flex flex-wrap gap-2">
            {["摄入 686kcal", "温度适宜", "碳水占比较高", "未见洋葱过敏原"].map((tag) => (
              <span key={tag} className="rounded-full bg-emerald-100 px-3 py-1 text-xs font-black text-emerald-700">
                {tag}
              </span>
            ))}
          </div>
        </aside>
      </section>
    </div>
  );
}

function SummaryCard({ icon: Icon, label, value, helper }) {
  return (
    <article className="panel p-5">
      <div className="mb-4 inline-flex size-11 items-center justify-center rounded-2xl bg-emerald-50 text-emerald-700">
        <Icon className="size-5" aria-hidden="true" />
      </div>
      <p className="muted-label">{label}</p>
      <p className="mt-2 text-2xl font-black text-slate-950">{value}</p>
      <p className="mt-2 text-sm text-slate-500">{helper}</p>
    </article>
  );
}

function FoodFeedbackCard({ feedback }) {
  const warning = feedback.feedbackCode === "FOOD_WARNING";
  const matchedText = feedback.matched?.length ? `命中规则：${feedback.matched.join("、")}` : "";

  return (
    <div
      className={`mt-5 rounded-2xl border p-4 ${
        warning ? "border-rose-200 bg-rose-50 text-rose-800" : "border-emerald-200 bg-emerald-50 text-emerald-800"
      }`}
    >
      <p className="text-sm font-black">{warning ? "健康提醒" : "饮食状态"}</p>
      <p className="mt-2 text-sm font-semibold leading-6">
        {warning ? "当前菜品可能不适合该账号食用" : feedback.message}
      </p>
      <p className="mt-2 text-xs font-black opacity-80">
        {warning ? "请根据个人情况谨慎食用" : "当前餐盘未检测到明显饮食风险"}
      </p>
      {matchedText ? <p className="mt-2 text-xs font-black opacity-80">{matchedText}</p> : null}
    </div>
  );
}

function AdviceBlock({ title, body }) {
  return (
    <div className="rounded-2xl bg-slate-50 p-4">
      <p className="text-sm font-black text-slate-950">{title}</p>
      <p className="mt-2 text-sm font-semibold leading-6 text-slate-600">{body}</p>
    </div>
  );
}
