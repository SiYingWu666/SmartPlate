# Flask 数据中转服务

该服务用于接收 Titan 端上传的智能餐盘 JSON 数据，并向前端提供最近
记录查询接口。

## 运行

```bash
pip install -r requirements.txt
python app.py
```

默认地址：

```text
http://127.0.0.1:5000
```

## 接口

- `POST /upload`
- `GET /api/latest`
- `GET /api/records`

## 前端托管

默认托管 `../web/dist`。如需指定其他前端构建目录，可设置环境变量：

```bash
SMART_PLATE_WEB_DIST=/path/to/dist python app.py
```

## 上传日志

上传记录会保存到运行时文件 `uploads.jsonl`。这是本地运行数据，不应提交
到仓库。
