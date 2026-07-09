import { Flame, Scale, Thermometer, Waves } from "lucide-react";

export default function MealCard({ item }) {
  return (
    <article className="panel p-5">
      <div className="flex items-start justify-between gap-3">
        <div>
          <h3 className="text-lg font-bold text-slate-950">{item.name}</h3>
          <p className="mt-1 text-sm text-slate-500">识别置信度 {(item.confidence * 100).toFixed(1)}%</p>
        </div>
        <span className="rounded-full bg-emerald-100 px-3 py-1 text-xs font-bold text-emerald-700">
          已识别
        </span>
      </div>

      <div className="mt-5 grid grid-cols-3 gap-3">
        <Metric icon={Scale} label="重量" value={`${item.weight}g`} />
        <Metric icon={Thermometer} label="温度" value={`${item.temperature}℃`} />
        <Metric icon={Flame} label="热量" value={`${item.calories}kcal`} />
      </div>

      <div className="mt-5">
        <div className="mb-2 flex items-center justify-between text-xs font-semibold text-slate-500">
          <span className="flex items-center gap-1">
            <Waves className="size-3.5" aria-hidden="true" />
            模型置信度
          </span>
          <span>{(item.confidence * 100).toFixed(1)}%</span>
        </div>
        <div className="h-2 rounded-full bg-slate-100">
          <div
            className="h-2 rounded-full bg-gradient-to-r from-emerald-500 to-cyan-500"
            style={{ width: `${item.confidence * 100}%` }}
          />
        </div>
      </div>
    </article>
  );
}

function Metric({ icon: Icon, label, value }) {
  return (
    <div className="rounded-xl bg-slate-50 p-3">
      <Icon className="mb-2 size-4 text-teal-600" aria-hidden="true" />
      <p className="text-xs font-semibold text-slate-500">{label}</p>
      <p className="mt-1 text-sm font-black text-slate-900">{value}</p>
    </div>
  );
}
