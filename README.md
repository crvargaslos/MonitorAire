

# Miniproyecto 1: PCB Monitor Portable de Calidad de Aire
## 1. Descripción del proyecto

Este proyecto consiste en el diseño y desarrollo de una placa de circuito impreso (PCB) para un sistema portátil de monitoreo de calidad del aire en interiores y exteriores.

El sistema utiliza un ESP32-S3 como unidad principal de procesamiento y adquisición de datos. Integra sensores para medir material particulado, temperatura, humedad y presión atmosférica. Además, incorpora una pantalla OLED para visualizar las mediciones y un zumbador alimentado a 3.3 VDC para futuras alertas acústicas.

La PCB busca integrar los diferentes sensores y actuadores en una plataforma compacta, facilitar las conexiones y permitir la alimentación mediante una batería recargable más adelante.

## 2. Objetivos

- Diseñar una PCB que integre el ESP32-S3 y los sensores del sistema.
- Implementar una alimentación portátil mediante una batería de ion-litio.
- Incorporar una etapa de regulación y elevación de tensión para los diferentes módulos.
- Facilitar la comunicación entre sensores y microcontrolador mediante UART, I2C y GPIO.
- Permitir la transmisión inalámbrica de las mediciones mediante Wi-Fi.
- Preparar el hardware para la adquisición de datos y la implementación futura de modelos de inteligencia artificial.

## 3. Hardware utilizado

| Componente | Función |
|---|---|
| ESP32-S3 WROOM-1 | Unidad principal de procesamiento |
| PMS3003 | Medición de PM1.0, PM2.5 y PM10 |
| BME280 | Medición de temperatura, humedad y presión |
| DHT22 | Medición adicional de temperatura y humedad |
| OLED SSD1306 0.96" | Visualización local de información |
| Zumbador pasivo | Señalización acústica |
| Batería 18650 | Alimentación portátil |
| TP4056 | Carga de la batería |
| XL6009 | Elevación de tensión |
| Regulador de 3.3 V | Alimentación de los componentes de 3.3 V |

## 4. Arquitectura de alimentación

El sistema contempla una alimentación basada en una batería recargable de ion-litio de 3.7 V nominales.

La arquitectura de alimentación propuesta es:

```text
       Batería 18650
          3.7 V
             |
             v
       Módulo TP4056
       (Carga de batería)
             |
             v
       Convertidor XL6009
          Elevación
             |
             v
           5 V
          /   \
         /     \
        v       v
    PMS3003   Regulador
              3.3 V
                |
        +-------+--------+
        |       |        |
        v       v        v
     ESP32-S3  BME280   DHT22
        |
        +---- OLED
        |
        +---- Zumbador
```

**Consideraciones de diseño:**

- La batería proporciona la fuente de energía del sistema.
- El TP4056 se utiliza para gestionar la carga de la batería.
- El XL6009 permite obtener una línea de alimentación de 5 V.
- Se contempla una línea regulada de 3.3 V para los componentes que la requieren.
- Todas las etapas deben compartir una referencia de tierra (GND).
- Debe verificarse la corriente máxima de cada etapa y el consumo total del sistema antes de fabricar la PCB.

> La arquitectura anterior representa la distribución de alimentación prevista. La selección definitiva de reguladores, protecciones y conexiones debe validarse mediante pruebas eléctricas.

## 5. Asignación de pines del ESP32-S3

La siguiente tabla presenta la asignación de pines definida para la integración de los periféricos.

| Periférico | Señal | GPIO |
|---|---|---:|
| PMS3003 | RX del sensor (TX del ESP32) | GPIO18 |
| PMS3003 | TX del sensor (RX del ESP32) | GPIO17 |
| PMS3003 | SET | GPIO4 |
| BME280 | SDA | GPIO9 |
| BME280 | SCL | GPIO13 |
| OLED SSD1306 | SDA | GPIO9 |
| OLED SSD1306 | SCL | GPIO13 |
| DHT22 | DATA | GPIO21 |
| Zumbador pasivo | Control PWM | GPIO10 |

### Interfaces de comunicación

- **UART:** comunicación con el PMS3003.
- **I2C:** comunicación compartida entre el BME280 y la pantalla OLED.
- **GPIO:** adquisición de datos del DHT22 y control del zumbador.
- **Wi-Fi:** transmisión inalámbrica de información hacia el servidor.

## 6. Sensores y periféricos

### PMS3003

Sensor encargado de medir la concentración de material particulado suspendido en el aire.

Variables obtenidas:

- PM1.0
- PM2.5
- PM10

Utiliza comunicación UART a 9600 baudios y se conecta al ESP32-S3 mediante GPIO17 y GPIO18.

### BME280

Sensor ambiental conectado mediante I2C. Permite obtener:

- Temperatura.
- Humedad relativa.
- Presión atmosférica.

### DHT22

Sensor digital utilizado para obtener una segunda referencia de temperatura y humedad relativa.

### OLED SSD1306

Pantalla de 0.96 pulgadas y resolución de 128 × 64 píxeles. Se utiliza para visualizar las mediciones y el estado de conexión del sistema.

Comparte el bus I2C con el BME280.

### Zumbador pasivo

Periférico de señalización acústica controlado mediante una señal PWM generada por el ESP32-S3.

Su activación automática dependerá de los criterios de alarma que se definan para el sistema.

## 7. Comunicación inalámbrica y almacenamiento

El ESP32-S3 se conecta mediante Wi-Fi a una unidad Radxa Dragon Q6A, que funciona como punto de acceso y servidor local.

La arquitectura de comunicación contempla:

```text
       ESP32-S3
           |
          Wi-Fi
           |
           v
   Radxa Dragon Q6A
           |
        MQTT
           |
           v
       Mosquitto
           |
           v
    Receptor Python
           |
           v
       Archivo CSV
```

El sistema utiliza MQTT para transmitir las mediciones y almacenar los registros en formato CSV.

Esta arquitectura permite centralizar los datos para su posterior análisis, visualización y entrenamiento de modelos de aprendizaje automático.

## 8. Diseño de la PCB

El diseño de la placa contempla los siguientes criterios:

- Integración del módulo ESP32-S3 WROOM-1.
- Distribución de conectores para los sensores y periféricos.
- Separación y distribución adecuada de las líneas de alimentación.
- Reducción de la longitud de las conexiones de comunicación.
- Acceso a puntos de prueba para facilitar la depuración.
- Distribución de componentes considerando sus dimensiones físicas.
- Facilidad de montaje y mantenimiento.

Se busca desarrollar una PCB compacta, con una distribución que facilite la integración del sistema completo.

## 9. Desarrollo y validación

El desarrollo se divide en las siguientes etapas:

- [x] Definición de los sensores y periféricos.
- [x] Selección del ESP32-S3 como unidad principal.
- [x] Definición de las asignaciones GPIO.
- [x] Definición de las interfaces UART e I2C.
- [x] Implementación de la infraestructura MQTT y almacenamiento CSV en la Radxa.
- [ ] Diseño y revisión del esquemático electrónico.
- [ ] Diseño del layout de la PCB.
- [ ] Verificación de las dimensiones y huellas de los componentes.
- [ ] Revisión de las pistas de alimentación y señal.
- [ ] Fabricación del prototipo.
- [ ] Pruebas eléctricas de alimentación.
- [ ] Validación de sensores y periféricos sobre la PCB.
- [ ] Pruebas de autonomía con batería.
- [ ] Validación del funcionamiento integral del sistema.

## 10. Tecnologías y herramientas

| Tecnología | Aplicación |
|---|---|
| ESP32-S3 | Procesamiento y adquisición |
| ESP-IDF | Desarrollo del firmware |
| UART | Comunicación con PMS3003 |
| I2C | Comunicación con BME280 y OLED |
| PWM / LEDC | Control del zumbador |
| Wi-Fi | Comunicación inalámbrica |
| MQTT | Transporte de mediciones |
| Python | Recepción y almacenamiento de datos |
| CSV | Registro de mediciones |

## 11. Trabajo futuro

- Finalizar el esquemático y el diseño físico de la PCB.
- Validar el sistema de alimentación y la autonomía de la batería.
- Implementar mecanismos de protección eléctrica.
- Realizar pruebas de funcionamiento continuo.
- Ampliar la recopilación de datos ambientales.
- Entrenar un modelo de aprendizaje automático para la clasificación y predicción del estado del aire.
- Evaluar la implementación de inferencia local mediante TensorFlow Lite Micro en el ESP32-S3.

## 12. Alcance del sistema

El dispositivo está orientado al monitoreo experimental de material particulado y variables ambientales. Las mediciones de PM1.0, PM2.5 y PM10, junto con las variables de temperatura, humedad y presión, permiten estudiar las condiciones del entorno.

El sistema no constituye por sí mismo un instrumento certificado de evaluación sanitaria ni mide gases como CO₂, CO, NO₂ u ozono.

---

**Estado del proyecto:** Desarrollo de hardware y diseño de PCB en proceso.

**Plataforma principal:** ESP32-S3 WROOM-1.

**Servidor de adquisición:** Radxa Dragon Q6A.
