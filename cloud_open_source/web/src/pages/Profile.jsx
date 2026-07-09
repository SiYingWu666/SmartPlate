import { Save, Scale, UserCog } from "lucide-react";
import { useMemo, useState } from "react";
import { getBmi, getBmiLabel, getGoalTip } from "../utils/userStorage";

const allergenOptions = ["花生", "海鲜", "鸡蛋", "牛奶", "大豆", "小麦", "洋葱"];
const preferenceOptions = ["清淡", "低盐", "高蛋白", "少油", "素食"];
const goals = ["减脂", "维持", "增肌", "控糖", "控盐"];
const activityLevels = ["低", "中", "高"];

export default function Profile({ profile, fatLossSettings, onSaveProfile, onSaveFatLossSettings }) {
  const [form, setForm] = useState(profile);
  const [settings, setSettings] = useState(fatLossSettings);
  const [saved, setSaved] = useState(false);
  const bmi = useMemo(() => getBmi(form), [form]);
  const bmiLabel = bmi ? getBmiLabel(bmi) : "待完善";

  function updateField(field, value) {
    setForm((current) => ({ ...current, [field]: value }));
  }

  function toggleList(field, value) {
    setForm((current) => {
      const list = current[field] || [];
      const nextList = list.includes(value) ? list.filter((item) => item !== value) : [...list, value];
      return { ...current, [field]: nextList };
    });
  }

  function handleSubmit(event) {
    event.preventDefault();
    onSaveProfile(form);
    onSaveFatLossSettings(settings);
    setSaved(true);
    window.setTimeout(() => setSaved(false), 1800);
  }

  return (
    <form className="grid gap-6 xl:grid-cols-[1fr_0.75fr]" onSubmit={handleSubmit}>
      <section className="panel p-6">
        <div className="flex items-center gap-3">
          <div className="rounded-2xl bg-emerald-50 p-3 text-emerald-700">
            <UserCog className="size-5" aria-hidden="true" />
          </div>
          <div>
            <p className="muted-label">健康信息</p>
            <h2 className="text-2xl font-black text-slate-950">个人档案</h2>
          </div>
        </div>

        <div className="mt-6 grid gap-4 md:grid-cols-2">
          <Field label="昵称" value={form.nickname} onChange={(value) => updateField("nickname", value)} />
          <SelectField label="性别" value={form.gender} options={["男", "女"]} onChange={(value) => updateField("gender", value)} />
          <Field label="年龄" value={form.age} type="number" onChange={(value) => updateField("age", value)} />
          <Field label="身高 cm" value={form.height} type="number" onChange={(value) => updateField("height", value)} />
          <Field label="体重 kg" value={form.weight} type="number" onChange={(value) => updateField("weight", value)} />
          <SelectField label="目标" value={form.goal} options={goals} onChange={(value) => updateField("goal", value)} />
          <SelectField label="活动水平" value={form.activityLevel} options={activityLevels} onChange={(value) => updateField("activityLevel", value)} />
          <Field label="忌口/不喜欢的食物" value={form.dislikedFoods} onChange={(value) => updateField("dislikedFoods", value)} />
        </div>

        <OptionGroup title="过敏原" options={allergenOptions} selected={form.allergens || []} onToggle={(value) => toggleList("allergens", value)} tone="rose" />
        <OptionGroup title="饮食偏好" options={preferenceOptions} selected={form.preferences || []} onToggle={(value) => toggleList("preferences", value)} tone="emerald" />

        <button
          type="submit"
          className="mt-6 inline-flex min-h-12 items-center justify-center gap-2 rounded-xl bg-gradient-to-r from-emerald-500 to-cyan-500 px-6 text-sm font-black text-white shadow-lg shadow-emerald-700/20 transition duration-200 hover:-translate-y-0.5 hover:shadow-xl"
        >
          <Save className="size-5" aria-hidden="true" />
          保存健康信息
        </button>
        {saved ? <span className="ml-3 text-sm font-black text-emerald-700">已保存</span> : null}
      </section>

      <aside className="flex flex-col gap-6">
        <section className="panel p-6">
          <div className="flex items-center gap-3">
            <div className="rounded-2xl bg-blue-50 p-3 text-blue-700">
              <Scale className="size-5" aria-hidden="true" />
            </div>
            <div>
              <p className="muted-label">BMI</p>
              <h2 className="text-xl font-black text-slate-950">身体指标</h2>
            </div>
          </div>
          <p className="mt-6 text-5xl font-black text-slate-950">{bmi || "--"}</p>
          <p className="mt-2 text-lg font-black text-emerald-700">{bmiLabel}</p>
          <p className="mt-4 text-sm leading-6 text-slate-500">{getGoalTip(form.goal)}</p>
        </section>

        <section className="panel p-6">
          <p className="muted-label">减脂模式</p>
          <div className="mt-3 flex items-center justify-between gap-4">
            <div>
              <h2 className="text-xl font-black text-slate-950">热量控制</h2>
              <p className="mt-1 text-sm text-slate-500">开启后首页会突出目标进度。</p>
            </div>
            <button
              type="button"
              onClick={() => setSettings((current) => ({ ...current, enabled: !current.enabled }))}
              className={`min-h-10 rounded-full px-4 text-sm font-black transition ${
                settings.enabled ? "bg-emerald-500 text-white" : "bg-slate-100 text-slate-600"
              }`}
            >
              {settings.enabled ? "已开启" : "已关闭"}
            </button>
          </div>
          <label className="mt-5 flex flex-col gap-2">
            <span className="text-sm font-bold text-slate-700">每日目标热量</span>
            <input
              value={settings.dailyTarget}
              onChange={(event) => setSettings((current) => ({ ...current, dailyTarget: event.target.value }))}
              className="rounded-2xl border border-slate-200 bg-white px-4 py-3 text-base font-bold text-slate-900 outline-none focus:border-emerald-400"
              type="number"
            />
          </label>
        </section>
      </aside>
    </form>
  );
}

function Field({ label, value, onChange, type = "text" }) {
  return (
    <label className="flex flex-col gap-2">
      <span className="text-sm font-bold text-slate-700">{label}</span>
      <input
        value={value}
        onChange={(event) => onChange(event.target.value)}
        className="rounded-2xl border border-slate-200 bg-white px-4 py-3 text-base font-bold text-slate-900 outline-none focus:border-emerald-400"
        type={type}
      />
    </label>
  );
}

function SelectField({ label, value, options, onChange }) {
  return (
    <label className="flex flex-col gap-2">
      <span className="text-sm font-bold text-slate-700">{label}</span>
      <select
        value={value}
        onChange={(event) => onChange(event.target.value)}
        className="rounded-2xl border border-slate-200 bg-white px-4 py-3 text-base font-bold text-slate-900 outline-none focus:border-emerald-400"
      >
        {options.map((option) => (
          <option key={option}>{option}</option>
        ))}
      </select>
    </label>
  );
}

function OptionGroup({ title, options, selected, onToggle, tone }) {
  const activeClass = tone === "rose" ? "bg-rose-100 text-rose-700 border-rose-200" : "bg-emerald-100 text-emerald-700 border-emerald-200";

  return (
    <div className="mt-6">
      <p className="text-sm font-bold text-slate-700">{title}</p>
      <div className="mt-3 flex flex-wrap gap-2">
        {options.map((option) => {
          const active = selected.includes(option);
          return (
            <button
              key={option}
              type="button"
              onClick={() => onToggle(option)}
              className={`rounded-full border px-4 py-2 text-sm font-black transition hover:-translate-y-0.5 ${
                active ? activeClass : "border-slate-200 bg-white text-slate-600"
              }`}
            >
              {option}
            </button>
          );
        })}
      </div>
    </div>
  );
}
