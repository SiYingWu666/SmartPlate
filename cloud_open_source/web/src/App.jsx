import { BarChart3, HeartPulse, History as HistoryIcon, LayoutDashboard, ScanLine, Sparkles } from "lucide-react";
import { useEffect, useState } from "react";
import CurrentMeal from "./pages/CurrentMeal";
import Dashboard from "./pages/Dashboard";
import History from "./pages/History";
import Profile from "./pages/Profile";
import Recommendation from "./pages/Recommendation";
import Trends from "./pages/Trends";
import { clearRecords, deleteRecord, getRecords, saveRecord, seedSampleRecords } from "./utils/storage";
import { getFatLossSettings, getProfile, saveFatLossSettings, saveProfile } from "./utils/userStorage";

const tabs = [
  { id: "dashboard", label: "饮食记录总览", icon: LayoutDashboard },
  { id: "current", label: "当前用餐数据", icon: ScanLine },
  { id: "recommendation", label: "个性化建议", icon: Sparkles },
  { id: "profile", label: "个人档案", icon: HeartPulse },
  { id: "history", label: "历史饮食记录", icon: HistoryIcon },
  { id: "trends", label: "饮食趋势分析", icon: BarChart3 },
];

export default function App() {
  const [activeTab, setActiveTab] = useState("dashboard");
  const [records, setRecords] = useState([]);
  const [saveState, setSaveState] = useState("idle");
  const [profile, setProfile] = useState(() => getProfile());
  const [fatLossSettings, setFatLossSettings] = useState(() => getFatLossSettings());

  useEffect(() => {
    setRecords(getRecords());
  }, []);

  function handleSaveRecord(record) {
    saveRecord(record);
    setRecords(getRecords());
  }

  function handleDelete(id) {
    deleteRecord(id);
    setRecords(getRecords());
  }

  function handleClear() {
    clearRecords();
    setRecords([]);
  }

  function handleSeed() {
    setRecords(seedSampleRecords());
  }

  function handleSaveProfile(nextProfile) {
    setProfile(saveProfile(nextProfile));
  }

  function handleSaveFatLossSettings(nextSettings) {
    setFatLossSettings(saveFatLossSettings(nextSettings));
  }

  return (
    <main className="min-h-screen bg-[radial-gradient(circle_at_top_left,#ccfbf1_0,#ecfeff_28%,#eef7f4_58%,#e5eefb_100%)]">
      <div className="mx-auto flex min-h-screen w-full max-w-7xl flex-col px-4 py-6 sm:px-6 lg:px-8">
        <header className="mb-6 rounded-[2rem] border border-white/70 bg-slate-950 px-5 py-6 text-white shadow-soft sm:px-8">
          <div className="flex flex-col gap-6 xl:flex-row xl:items-start xl:justify-between">
            <div>
              <h1 className="text-3xl font-black leading-tight sm:text-5xl">智能餐盘云端饮食记录平台</h1>
              <p className="mt-3 text-base font-semibold text-cyan-100 sm:text-lg">
                菜品识别 · 重量采集 · 温度监测 · 热量记录
              </p>
            </div>

            <div className="flex items-center gap-3 rounded-2xl border border-cyan-300/20 bg-white/8 px-4 py-3">
              <div className="inline-flex size-10 items-center justify-center rounded-full bg-emerald-400 text-sm font-black text-slate-950">
                张
              </div>
              <div className="min-w-0">
                <p className="truncate text-sm font-black text-white">{profile.nickname}</p>
                <p className="text-xs font-semibold text-cyan-100">个人饮食档案</p>
              </div>
            </div>
          </div>

          <nav className="mt-6 flex flex-wrap gap-2" aria-label="页面导航">
            {tabs.map((tab) => {
              const Icon = tab.icon;
              const selected = activeTab === tab.id;

              return (
                <button
                  key={tab.id}
                  type="button"
                  onClick={() => setActiveTab(tab.id)}
                  className={`inline-flex min-h-11 items-center gap-2 rounded-xl px-4 text-sm font-black transition duration-200 ${
                    selected
                      ? "bg-emerald-400 text-slate-950 shadow-lg shadow-emerald-900/20"
                      : "bg-white/10 text-cyan-50 hover:-translate-y-0.5 hover:bg-white/16"
                  }`}
                >
                  <Icon className="size-4" aria-hidden="true" />
                  {tab.label}
                </button>
              );
            })}
          </nav>
        </header>

        <div className="flex-1">
          {activeTab === "dashboard" ? <Dashboard records={records} profile={profile} fatLossSettings={fatLossSettings} /> : null}
          {activeTab === "current" ? (
            <CurrentMeal onSaveRecord={handleSaveRecord} saveState={saveState} setSaveState={setSaveState} />
          ) : null}
          {activeTab === "recommendation" ? <Recommendation profile={profile} fatLossSettings={fatLossSettings} /> : null}
          {activeTab === "profile" ? (
            <Profile
              profile={profile}
              fatLossSettings={fatLossSettings}
              onSaveProfile={handleSaveProfile}
              onSaveFatLossSettings={handleSaveFatLossSettings}
            />
          ) : null}
          {activeTab === "history" ? (
            <History records={records} onDelete={handleDelete} onClear={handleClear} onSeed={handleSeed} />
          ) : null}
          {activeTab === "trends" ? <Trends records={records} /> : null}
        </div>

        <footer className="mt-8 rounded-2xl border border-white/70 bg-white/70 px-5 py-4 text-center text-sm font-semibold text-slate-500 backdrop-blur">
          数据已同步至饮食记录系统，可用于历史查询与趋势分析。
        </footer>
      </div>
    </main>
  );
}
