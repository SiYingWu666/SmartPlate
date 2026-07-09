# 智能餐盘云端饮食记录平台

本目录包含智能餐盘的本地云端展示与数据中转代码：

```text
cloud_open_source/
  web/       React + Vite + Tailwind CSS 前端
  server/    Flask 数据中转服务
```

## 前端运行

```bash
cd web
npm install
npm run dev
```

浏览器打开终端输出的本地地址，通常是：

```text
http://localhost:5173
```

## Flask 数据中转运行

先构建前端：

```bash
cd web
npm install
npm run build
```

再启动 Flask：

```bash
cd ../server
pip install -r requirements.txt
python app.py
```

浏览器打开：

```text
http://127.0.0.1:5000
```

## 接口

- `POST /upload`：接收 Titan 端上传的餐前/餐后饮食 JSON。
- `GET /api/latest`：返回最近一次餐盘记录。
- `GET /api/records`：返回最近 20 条餐盘记录。
- `GET /`：访问构建后的前端页面。

## 数据说明

前端包含本地示例数据，便于页面首次打开和界面展示。Flask 收到的
上传记录会追加保存到运行时文件 `uploads.jsonl`，该文件不提交到仓库。
