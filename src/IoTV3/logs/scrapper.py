#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import csv
import re
import sys
from pathlib import Path

# Patrones para extraer los datos deseados
RE_PMS = re.compile(
    r"PMS3003\s*\|\s*PM1:\s*([-\d.]+)\s*\|\s*PM2\.5:\s*([-\d.]+)\s*\|\s*PM10:\s*([-\d.]+)",
    re.IGNORECASE
)

RE_BME = re.compile(
    r"BME280\s*\|\s*T:\s*([-\d.]+)\s*C\s*\|\s*H:\s*([-\d.]+)\s*%\s*\|\s*P:\s*([-\d.]+)\s*hPa",
    re.IGNORECASE
)

RE_DHT = re.compile(
    r"DHT22\s*\|\s*T:\s*([-\d.]+)\s*C\s*\|\s*H:\s*([-\d.]+)\s*%",
    re.IGNORECASE
)

SEPARADOR = "========== CALIDAD DEL AIRE =========="

COLUMNAS = [
    "PM1",
    "PM2.5",
    "PM10",
    "BME280_T",
    "BME280_H",
    "BME280_P",
    "DHT22_T",
    "DHT22_H",
]


def extraer_bloque(lineas):
    """Extrae los datos deseados de un bloque de log."""
    datos = {}

    for linea in lineas:
        m = RE_PMS.search(linea)
        if m:
            datos["PM1"] = m.group(1)
            datos["PM2.5"] = m.group(2)
            datos["PM10"] = m.group(3)
            continue

        m = RE_BME.search(linea)
        if m:
            datos["BME280_T"] = m.group(1)
            datos["BME280_H"] = m.group(2)
            datos["BME280_P"] = m.group(3)
            continue

        m = RE_DHT.search(linea)
        if m:
            datos["DHT22_T"] = m.group(1)
            datos["DHT22_H"] = m.group(2)
            continue

        # Se ignoran MQ-7, MQ135, tiempos, CSV, etc.

    return datos


def filtrar_log_a_csv(archivo_entrada, archivo_salida):
    archivo_entrada = Path(archivo_entrada)
    archivo_salida = Path(archivo_salida)

    if not archivo_entrada.exists():
        raise FileNotFoundError(f"No existe el archivo: {archivo_entrada}")

    filas = []
    bloque_actual = []

    with archivo_entrada.open("r", encoding="utf-8", errors="ignore") as f:
        for linea in f:
            linea = linea.rstrip("\n\r")

            if linea.strip() == SEPARADOR:
                if bloque_actual:
                    datos = extraer_bloque(bloque_actual)
                    if datos:
                        filas.append(datos)
                    bloque_actual = []
                continue

            bloque_actual.append(linea)

    # Procesar el último bloque si el archivo no termina en separador
    if bloque_actual:
        datos = extraer_bloque(bloque_actual)
        if datos:
            filas.append(datos)

    with archivo_salida.open("w", encoding="utf-8", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=COLUMNAS, extrasaction="ignore")
        writer.writeheader()
        for fila in filas:
            writer.writerow({col: fila.get(col, "") for col in COLUMNAS})

    print(f"OK: {len(filas)} bloques exportados a {archivo_salida}")


def main():
    if len(sys.argv) != 3:
        print("Uso:")
        print("  python filtrar_calidad_aire.py archivo_log.txt salida.csv")
        sys.exit(1)

    archivo_entrada = sys.argv[1]
    archivo_salida = sys.argv[2]

    filtrar_log_a_csv(archivo_entrada, archivo_salida)


if __name__ == "__main__":
    main()