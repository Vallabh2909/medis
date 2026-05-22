import express, { type Request, type Response } from "express";
import Redis from "ioredis";

const app = express();
app.use(express.json());

// Connect to Medis server (Redis-compatible) on port 6379
// enableReadyCheck: false  → skips the INFO command ioredis sends on startup
//                            (Medis doesn't implement INFO yet)
const redis = new Redis({
  host: "127.0.0.1",
  port: 6379,
  lazyConnect: true,
  enableReadyCheck: false,    // don't send INFO on connect
  enableOfflineQueue: false,  // fail fast if not connected
  retryStrategy: (times) => {
    const delay = Math.min(times * 100, 2000);
    console.log(`[Redis] Reconnecting... attempt ${times}`);
    return delay;
  },
});

redis.on("connect", () => console.log("[Redis] Connected to Medis server ✅"));
redis.on("error", (err) => console.error("[Redis] Error:", err.message));

// ─── Routes ────────────────────────────────────────────────────────────────

// Health check
app.get("/", (_req: Request, res: Response) => {
  res.json({ status: "ok", message: "Medis Express client is running" });
});

// SET key
// POST /set  { "key": "foo", "value": "bar" }
app.post("/set", async (req: Request, res: Response) => {
  const { key, value } = req.body as { key?: string; value?: string };
  if (!key || value === undefined) {
    return res.status(400).json({ error: "key and value are required" });
  }
  const reply = await redis.set(key, value);
  res.json({ reply });
});

// GET key
// GET /get/:key
app.get("/get/:key", async (req: Request, res: Response) => {
  const { key } = req.params;
  const value = await redis.get(key);
  if (value === null) {
    return res.status(404).json({ error: `Key "${key}" not found` });
  }
  res.json({ key, value });
});

// DEL key
// DELETE /del/:key
app.delete("/del/:key", async (req: Request, res: Response) => {
  const { key } = req.params;
  const count = await redis.del(key);
  res.json({ deleted: count });
});

// PING - test raw connection to medis
app.get("/ping", async (_req: Request, res: Response) => {
  const pong = await redis.ping();
  res.json({ response: pong });
});

// ─── Start ─────────────────────────────────────────────────────────────────

const PORT = process.env.PORT ?? 3000;

await redis.connect();

app.listen(PORT, () => {
  console.log(`\n🚀 Express server running at http://localhost:${PORT}`);
  console.log("   Available routes:");
  console.log("   GET  /ping");
  console.log("   GET  /get/:key");
  console.log("   POST /set        { key, value }");
  console.log("   DELETE /del/:key\n");
});
