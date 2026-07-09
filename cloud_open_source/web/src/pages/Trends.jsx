import { ChartNoAxesColumnIncreasing, PieChart } from "lucide-react";
import TrendBar from "../components/TrendBar";

const mealSlots = [
  { label: "早餐", hours: [5, 11], color: "bg-emerald-500" },
  { label: "午餐", hours: [11, 16], color: "bg-cyan-500" },
  { label: "晚餐", hours: [16, 23], color: "bg-blue-600" },
];

export default function Trends({ records }) {
  const dailyData = getLastSevenDays(records);
  const maxCalories = Math.max(...dailyData.map((day) => day.value), 1);
  const slotData = getMealSlotData(records);
  const totalSlotCalories = slotData.reduce((sum, slot) => sum + slot.value, 0) || 1;

  return (
    <div className="grid gap-6 xl:grid-cols-[1.35fr_0.65fr]">
      <section className="panel p-6">
        <div className="flex items-center gap-3">
          <div className="rounded-2xl bg-emerald-50 p-3 text-emerald-700">
            <ChartNoAxesColumnIncreasing className="size-5" aria-hidden="true" />
          </div>
          <div>
            <p className="muted-label">7 日趋势</p>
            <h2 className="text-2xl font-black text-slate-950">近 7 天热量趋势</h2>
          </div>
        </div>
        <div className="mt-8 flex gap-3 overflow-x-auto pb-2">
          {dailyData.map((day) => (
            <TrendBar key={day.label} label={day.label} value={day.value} max={maxCalories} />
          ))}
        </div>
      </section>

      <section className="panel p-6">
        <div className="flex items-center gap-3">
          <div className="rounded-2xl bg-cyan-50 p-3 text-cyan-700">
            <PieChart className="size-5" aria-hidden="true" />
          </div>
          <div>
            <p className="muted-label">餐次分布</p>
            <h2 className="text-2xl font-black text-slate-950">餐后热量分布</h2>
          </div>
        </div>

        <div className="mt-8 flex flex-col gap-5">
          {slotData.map((slot) => {
            const percent = Math.round((slot.value / totalSlotCalories) * 100);

            return (
              <div key={slot.label}>
                <div className="mb-2 flex items-center justify-between text-sm">
                  <span className="font-bold text-slate-800">{slot.label}</span>
                  <span className="font-black text-slate-950">{slot.value} kcal · {percent}%</span>
                </div>
                <div className="h-3 rounded-full bg-slate-100">
                  <div className={`h-3 rounded-full ${slot.color}`} style={{ width: `${percent}%` }} />
                </div>
              </div>
            );
          })}
        </div>

        <div className="mt-8 rounded-2xl bg-slate-900 p-5 text-white">
          <p className="text-sm font-semibold text-emerald-200">趋势解读</p>
          <p className="mt-2 text-2xl font-black">
            {dailyData[dailyData.length - 1]?.value || 0} kcal
          </p>
          <p className="mt-2 text-sm leading-6 text-slate-300">
            当前热量变化已按饮食记录汇总，可用于 7 日、30 日和个人营养目标分析。
          </p>
        </div>
      </section>
    </div>
  );
}

function getLastSevenDays(records) {
  const now = new Date();

  return Array.from({ length: 7 }, (_, index) => {
    const date = new Date(now);
    date.setDate(now.getDate() - (6 - index));
    const key = date.toDateString();
    const value = records
      .filter((record) => new Date(record.createdAt).toDateString() === key)
      .reduce((sum, record) => sum + record.totalCalories, 0);

    return {
      label: `${date.getMonth() + 1}/${date.getDate()}`,
      value,
    };
  });
}

function getMealSlotData(records) {
  return mealSlots.map((slot) => {
    const value = records
      .filter((record) => {
        const hour = new Date(record.createdAt).getHours();
        return hour >= slot.hours[0] && hour < slot.hours[1];
      })
      .reduce((sum, record) => sum + record.totalCalories, 0);

    return { ...slot, value };
  });
}
