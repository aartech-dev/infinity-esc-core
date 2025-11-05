# Telemetry Streaming & AI

NOTICE: This document is currently outdated due to recent code changes. An updated version (v1.2.0) will be published soon.

This guide shows how to bridge UART telemetry to Kafka/RabbitMQ and run real-time analytics or ML/AI pipelines (Spark, Flink, etc.).

## Architecture
```
ESC (UART) --> Bridge (PC/RPi) --> Kafka/RabbitMQ --> Spark/Flink/Beam --> Storage/Dash
```

## Message Format
Prefer JSON/Avro/Proto with:
- `ts_ms`, `board_id`, `fw`, and payload fields (vBus, temp, theta, fe_hz, svpwm_scale, iq/id references…).

## Python Bridge (Kafka)
```python
# tools/telemetry_bridge_kafka.py
import json, time, serial
from confluent_kafka import Producer

SERIAL_DEV = "/dev/ttyUSB0"
BAUD       = 115200
KAFKA_BOOT = "localhost:9092"
TOPIC      = "esc.telemetry"

def parse_line(line: str) -> dict:
    d = {}
    for tok in line.strip().split(","):
        if "=" in tok:
            k, v = tok.split("=", 1)
            try: d[k] = float(v)
            except: d[k] = v
    return d

p = Producer({"bootstrap.servers": KAFKA_BOOT})
ser = serial.Serial(SERIAL_DEV, BAUD, timeout=0.2)

while True:
    raw = ser.readline().decode(errors="ignore")
    if not raw: continue
    doc = parse_line(raw)
    doc["ts_ms"] = int(time.time() * 1000)
    doc["board_id"] = "remora-001"
    p.produce(TOPIC, json.dumps(doc).encode("utf-8"))
    p.poll(0)
```

## Spark Structured Streaming (example)
```python
from pyspark.sql import SparkSession
from pyspark.sql.functions import from_json, col
from pyspark.sql.types import *

schema = StructType([
    StructField("ts_ms", LongType()),
    StructField("vbus_V", DoubleType()),
    StructField("temp_C", DoubleType()),
    StructField("fe_hz", DoubleType()),
    StructField("svpwm_scale", DoubleType()),
])

spark = SparkSession.builder.appName("ESC-Streaming").getOrCreate()

df = spark.readStream.format("kafka")     .option("kafka.bootstrap.servers", "localhost:9092")     .option("subscribe", "esc.telemetry")     .load()

j = df.selectExpr("CAST(value AS STRING) as json")       .select(from_json(col("json"), schema).alias("d")).select("d.*")

alerts = j.where(col("temp_C") > 80.0)

query = alerts.writeStream.outputMode("append")     .format("console").start()

query.awaitTermination()
```

## Security
- Use TLS/SASL for brokers, sign device messages if needed (HMAC).
- Avoid sensitive data; focus on operational telemetry.

## Dashboards
- Grafana, Superset, or custom web UIs via WebSockets.
