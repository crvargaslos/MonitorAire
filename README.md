# Desarrollo de un sistema de monitoreo de calidad del aire basado en ESP32-S3
Proyecto Sistemas embebidos 2026-2


Integrantes:
- Cristian Yesid Vargas Losada

# **Contenido**
1. [Planteamiento y funcionamiento del sistema de monitoreo de calidad del aire](#1-planteamiento-y-funcionamiento-del-sistema-de-monitoreo-de-calidad-del-aire)
2. [Arquitectura general de funcionamiento](#2-arquitectura-general-de-funcionamiento)
3. [Estación de calidad de aire](#3-estación-de-calidad-de-aire---miniproyecto-1)
4. [Comunicación de sistema de monitoreo de aire](#14-sistema-de-entrenamiento-de-estación-de-monitoreo-de-aire---mini-proyecto-2)
5. [Estado de desarrollo](#19-estado-del-desarrollo)
5. [Conclusiones](#20-conclusiones)

## 1. Planteamiento y funcionamiento del sistema de monitoreo de calidad del aire

El sistema de monitoreo de calidad del aire se plantea como una plataforma inteligente de adquisición, procesamiento y análisis de variables ambientales, diseñada para identificar cambios en las condiciones del aire y anticipar posibles escenarios de incremento de concentraciones de material particulado.

La arquitectura se fundamenta en la integración de dos unidades de procesamiento con funciones diferenciadas: una **unidad de control microcontrolada (MCU), basada en el ESP32-S3**, y una **unidad de procesamiento principal (MPU), implementada mediante la Radxa Dragon Q6A**, donde esta distribución permite separar las tareas de adquisición de datos en tiempo real de las operaciones de procesamiento, almacenamiento, análisis y entrenamiento de modelos de inteligencia artificial en el borde.

El ESP32-S3 constituiría la unidad de adquisición y control del dispositivo con sensores de temperatura, humedad, presión y de material particulado, y la función principal consiste en recibir y procesar las mediciones provenientes de los sensores, organizar la información y transmitirla inalámbricamente por WiFi hacia la MPU. Por su parte, la Radxa Dragon Q6A funcionaría como unidad central de procesamiento, almacenamiento y análisis, donde se ejecutan los servicios necesarios para administrar los registros y desarrollar los modelos de aprendizaje automático. A partir de la información recopilada, se busca implementar un sistema de inteligencia artificial capaz de reconocer patrones temporales y predecir posibles variaciones en las condiciones de calidad del aire que con estas predicciones permitirían generar alertas que serán comunicadas nuevamente al dispositivo, donde se activarán los actuadores mediante señales audibles y visuales.

De esta manera, el sistema no se limita a presentar mediciones instantáneas, sino que busca evolucionar hacia una plataforma de monitoreo predictivo con capacidad de análisis local y respuesta automática.

## 2. Arquitectura general de funcionamiento

La arquitectura se organiza en cinco etapas principales:

1. Adquisición mediante sensores de variables ambientales como temperatura, humedad, presión, material particulado de tamaños 1, 2.5 y 10 micrómetros.
2. Procesamiento inicial mediante el ESP32-S3.
3. Comunicación inalámbrica con la Radxa Dragon Q6A.
4. Procesamiento de información e inteligencia artificial.
5. Generación de alertas y envío de alertas a los actuadores.


![Diagrama de Bloques](./images/FlujoSistema.png)


## 3. Estación de calidad de aire - Miniproyecto 1

El presente proyecto comprende el diseño, desarrollo e implementación de una estación portatil para el monitoreo de variables relacionadas con la calidad del aire y ambientales mediante sensores de material particulado y variables ambientales, un microcontrolador ESP32-S3, una pantalla OLED y un sistema de comunicación inalámbrica para transmitir las mediciones hacia un servidor local.

Inicialmente se establecieron los requerimientos de hardware funcionales y eléctricos del sistema donde se seleccionaron los componentes electrónicos con criterio de que sean de montaje superficial en lo posible y se diseñó el circuito esquemático y la placa de circuito impreso (PCB) mediante KiCad. Posteriormente, la PCB se fabricó mediante PCBWay y se realizó el montaje de loscomponentes mediante soldadura manual, y luego en la etapa de software se desarrolló el firmware utilizando ESP-IDF, con el objetivo de adquirir las mediciones de los sensores, procesarlas y transmitirlas mediante Wi-Fi. 


### 4. Objetivos

### 4.1. Objetivo general

Diseñar e implementar una estación de monitoreo de calidad del aire basado en ESP32-S3, integrando sensores ambientales, alimentación regulada, comunicación inalámbrica y almacenamiento de datos, con capacidad de recolectar y posteriormente predecir información mediante un modelo de inteligencia artificial.

### 4.2. Objetivos específicos

- Diseñar una PCB que integre el microcontrolador, los sensores y los circuitos auxiliares.
- Seleccionar componentes electrónicos de acuerdo con sus características eléctricas y funcionales.
- Implementar una etapa de alimentación de 5 VDC y regulación a 3.3 V.
- Incorporar protección contra descargas electrostáticas en las conexiones correspondientes.
- Desarrollar el firmware mediante ESP-IDF.
- Implementar la adquisición periódica de las variables ambientales.
---

### 5. Diseño y selección del hardware

#### 5.1. Unidad de procesamiento: Microcontrolador ESP32-S3

El componente principal de la PCB es el módulo ESP32-S3 WROOM-1-N8R8, encargado de coordinar la adquisición de datos, ejecutar el firmware y gestionar la comunicación inalámbrica.

Se seleccionó debido a las siguientes características:

- Sus dos núcleos Xtensa LX7 a 240 MHz incluyen instrucciones que soportal redes neuronales y procesamiento de señal. No tiene una NPU dedicada sino con la aceleración sale de la propia CPU.
- Conectividad Wi-Fi 2.4 GHz y Bluetooth 5 LE integrada en el mismo chip.. 
- Interfaces UART e I2C para periféricos.
- Tiene 512 KB de SRAM interna, soporta PSRAM externa y el módulo N8R8 trae 8 MB, lo que permite modelos más grandes.
- Compatibilidad con ESP-IDF.

#### 5.2. Sensor de material particulado PMS3003

El PMS3003 fue seleccionado para medir la concentración de partículas suspendidas en el aire debido a disponibilidad local.

Este sensor permite obtener tres variables:

- PM1.0: concentración de partículas con diámetro aerodinámico equivalente de hasta aproximadamente 1 µm.
- PM2.5: concentración de partículas de hasta aproximadamente 2.5 µm.
- PM10: concentración de partículas de hasta aproximadamente 10 µm.

Las mediciones se expresan en microgramos por metro cúbico (µg/m³).

La información obtenida por el sensor se transmite al ESP32-S3 mediante una comunicación serial UART y la entrada recibida es una trama de 16 bits, donde realiza su decodificación para obtener los valores correspondientes a cada concentración de material particulado. El microcontrolador identifica el encabezado de la trama, extrae los bytes correspondientes a cada medición y verifica que la información recibida sea válida mediante una comprobación de suma de verificación (checksum).
Cuando el aire atraviesa la cámara de medición, las partículas interactúan con la luz emitida y el sistema óptico detecta la dispersión y utiliza el procesamiento interno del sensor para estimar la concentración de material particulado.

![PMS3003](./images/imagePMS.png.png)

#### 5.3. Sensor ambiental BME280

El BME280 fue seleccionado para obtener variables ambientales de humedad relativa, presión atmosférica y temperatura, para complementar con las mediciones del PMS3003.

El BME280 integra tres elementos de detección:

1. Un sensor de temperatura basado en un elemento semiconductor.
2. Un sensor capacitivo para medir la humedad relativa.
3. Un sensor de presión basado en un elemento piezorresistivo.

El dispositivo convierte las señales internas en valores digitales que pueden ser leídos mediante el protocolo I2C.
Se seleccionó el BME280 porque hubo disponibilidad local e integra tres sensores en uno solo y utiliza una interfaz digital, que simplifica conexiones.


#### 5.4. Sensor DHT22

El DHT22 se incorporó como un sensor complementario de temperatura y humedad relativa, donde utiliza un elemento capacitivo para determinar la humedad relativa y un termistor para medir la temperatura. Su electrónica interna procesa las señales y transmite los resultados mediante una comunicación digital de un solo hilo de datos. Se incorporó para disponer de una segunda referencia de temperatura y humedad, y comparar las mediciones obtenidas por dos dispositivos diferentes y estudiar posibles diferencias entre sus lecturas.

#### 5.5. Pantalla OLED SSD1306

Se integró una pantalla OLED de 0.96 pulgadas, con controlador SSD1306 que recibe los datos mediante el protocolo I2C y con resolución de 128 × 64 píxeles. Su función es mostrar localmente las mediciones y el estado general del dispositivo.

Se seleccionó por su tamaño reducido, disponibilidad propia, bajo consumo relativo y facilidad de integración al compartir conexiones con el BME280.

#### 5.6. Zumbador pasivo

Se incorporó un zumbador pasivo como actuador de señalización acústica. A diferencia de un zumbador activo, que incorpora un oscilador interno, el modelo pasivo necesita recibir una señal eléctrica periódica para generar sonido  y su función prevista es generar alertas cuando el sistema identifique una condición que cumpla los criterios establecidos para una alarma.

#### 5.7. Alimentación principal de 5 VDC

Para alimentar el sistema se estableció una entrada de 5 VDC proveniente de un cargador conectado a la red eléctrica. Esta decisión permite utilizar una fuente externa comercial y disponer de una tensión de entrada común para los componentes que requieren 5 V como el sensor PMS3003 y para la etapa regulable a 3.3 V.

La distribución general de alimentación se plantea de la siguiente manera:

![Alimentación](./images/Alimentacion.drawio.png)

Para obtener la tensión de alimentación del ESP32-S3 y de los periféricos de 3.3 V se seleccionó el regulador lineal AMS1117-3.3 debido a la simplicidad de su implementación y a la reducción de componentes externos, priorizando una etapa de regulación sencilla a partir de la fuente de 5 VDC disponible.

Entre sus ventajas se encuentran:

- Circuito de conexión sencillo.
- Pocos componentes auxiliares.
- Ausencia de una etapa de conmutación de alta frecuencia.
- Facilidad de integración en una PCB compacta.
- Bajo nivel de complejidad en el diseño y montaje.

El AMS1117-3.3 es un regulador lineal de tensión fija donde recibe una tensión superior a 3.3 V y mantiene una salida regulada cercana a 3.3 V, siempre que se respeten sus condiciones eléctricas de funcionamiento.

La conexión básica comprende:

- VIN: entrada de 5 VDC.
- GND: referencia común del circuito.
- VOUT: salida regulada de 3.3 V.

Se incorporan condensadores de desacoplamiento y filtrado de acuerdo con las recomendaciones del fabricante y el diseño de la PCB.

---


#### 5.8. Diodos Supresores de Transitorios PGB1010603NR

Se seleccionaron componentes PGB1010603NR de Littelfuse para incorporar protección frente a descargas electrostáticas (ESD), permitiend suprimir transitorios asociados a descargas electrostáticas en los circuitos impresos.

El supresor se conecta entre la línea que se desea proteger y la referencia de tierra, siguiendo la topología recomendada por el fabricante, y principalmente se colocaron en la etapa de comunicación entre nuestra USB-C D+ y D- y la ESP32-S3 para evitar problemas referentes a transmision y recepción de datos seriales.

Entre las consideraciónes para este supresor es 
- Ubicar el supresor lo más cerca posible del conector expuesto.
- Reducir la longitud de la conexión a GND.
- Evitar recorridos largos entre el conector y el elemento de protección.
- Mantener una conexión de tierra de baja impedancia.

---

### 6. Asignación de pines del ESP32-S3

La selección de GPIO se realizó considerando las interfaces de comunicación requeridas por los sensores y la disponibilidad de pines del módulo ESP32-S3.

Se buscó evitar conflictos entre periféricos y permitir que los sensores compartieran interfaces cuando el protocolo lo permite.

#### 6.1. Tabla de conexiones

| Componente | Señal | GPIO | Interfaz |
|---|---|---:|---|
| PMS3003 | RX del sensor / TX del ESP32 | GPIO18 | UART |
| PMS3003 | TX del sensor / RX del ESP32 | GPIO17 | UART |
| PMS3003 | SET | GPIO4 | GPIO |
| BME280 | SDA | GPIO9 | I2C |
| BME280 | SCL | GPIO13 | I2C |
| OLED SSD1306 | SDA | GPIO9 | I2C |
| OLED SSD1306 | SCL | GPIO13 | I2C |
| DHT22 | DATA | GPIO21 | GPIO |
| Zumbador | Control | GPIO10 | PWM / LEDC |


Para el PMS3003 utiliza UART para transmitir sus mediciones, y se asignaron dos GPIO de UART a 9600 baudios, con configuración de 8 bits de datos, sin paridad y un bit de parada (9600 8N1) para establecer una comunicación serial bidireccional:

- GPIO17: RX de ESP32-S3 a TX de PMS3003.
- GPIO18: TX de ESP32-S3 a RX de PMS3003.

Además, el pin SET se asignó a GPIO4 para controlar el estado de funcionamiento del sensor.

Para los componentes que utilizan I2C como el BME280 y OLED, se utilizaron

- GPIO9: SDA.
- GPIO13: SCL.

El DHT22 utiliza una comunicación digital de un solo hilo. Se asignó GPIO21 para recibir la información de temperatura y humedad.

Se utiliza un GPIO independiente debido a que su protocolo no corresponde a UART ni I2C.

Para el zumbador se asignó GPIO10 para generar la señal de control mediante PWM.

---

### 7. Diseño electrónico en KiCad

#### 7.1. Elaboración del esquemático

El diseño de la PCB comenzó con la elaboración del esquemático electrónico utilizando KiCad.

En esta etapa se representaron las conexiones eléctricas entre el ESP32-S3, los sensores, los reguladores y los elementos de protección.

El esquemático permitió definir la arquitectura general del circuito antes de realizar la distribución física de los componentes.

Se organizaron los bloques funcionales:

1. Alimentación de 5 VDC.
2. Regulación de 3.3 V.
3. Unidad de procesamiento ESP32-S3.
4. Interfaz UART del PMS3003.
5. Bus I2C del BME280 y OLED.
6. Interfaz digital del DHT22.
7. Control PWM del zumbador.
8. Protección ESD.
9. Interfaces para adición posible de sensores de gases.

![PCB](./images/schem.png)

#### 7.2. Selección de huellas

Después de definir el esquemático se asignaron las huellas correspondientes a los componentes. Se consideraron los encapsulados SMD de los reguladores, supresores ESD y componentes pasivos, además de las dimensiones del módulo ESP32-S3 y los conectores de los sensores.

#### 7.3. Ruteo y diseño de placa PCB

Una vez asignamos las huellas, se pasó al diseño de PCB en KiCad por dos capas, con un grosor de placa de 1.6 mm y material FR-4. Luego, se distribuyen la ubicación de cada componente en la placa de tál manera que sea lo más compacta posible. Se realizó el ruteo de las pistas de la PCB con las pistas de alimentación y tierra que requieren especial atención debido a que transportan la corriente consumida por los diferentes módulos. Se utiizaron pistas de 1 mm. 

Para las pistas de comunicación D+ y D-, se procuró que tengan la misma distancia entre el conector USB y el ESP32-S3 debido a que actuan como un par diferencial, y el más minimo disparidad de longitud entre pistas puede corromper la programación del firmware que se debe subir a la memoria del microcontrolador. 

Una vez tenido la PCB, verificamos las reglas con el DRC para revisar posibles malas conexiones y reglas de diseño.

Luego finalizado el diseño, KiCad permite generar los archivos necesarios para fabricar la PCB en Gerber, donde se exportó.

- Gerber de las capas de cobre.
- Gerber de máscara antisoldante.
- Gerber de serigrafía.
- Archivo de contorno de la placa.
- Archivo de perforaciones Excellon.

---

![Ruteo](./images/Layout.png)
![3D](./images/visor3dpcb.png)

### 8. Fabricación de la PCB mediante PCBWay

Una vez terminado el diseño en KiCad, los archivos de fabricación se enviaron a PCBWay para producir la placa física. [Ir a PCBWay](https://www.pcbway.com/)

PCBWay fue seleccionado como servicio de fabricación para convertir el diseño electrónico en una PCB fabricada debido a la complejidad que pueden realizar las PCB con los menores errores posibles, comparados con empresas nacionales que no suelen cumplir los estandares que se requirió para este proyecto. Las etapas de fabricación en PCBWay son

1. Cotización con dimensiones, cuantas placas pedir con mínimo de 5, especificando numero de capas, grosor y material de placa, serigrafía, margen y ancho de pistas, y mínimo diametro de vias, entre otras características.
2. Revisión de los archivos de fabricación de parte de PCBWay.
3. Confirmación del pedido, pago y envió Global Standard Shipping.
4. Fabricación de la placa 24 horas y envió de placa 10-20 dias habiles.
5. Recepción de la PCB.

![Fabricación](./images/comprobantefabricacion.png)
![FabricaciónF](./images/MVIMG_20261217_073001.jpg)
![FabricaciónB](./images/MVIMG_20261217_073004.jpg)

### 9. Montaje y soldadura manual

Después de recibir la PCB se realizó el montaje de los componentes mediante estación de soldadura propia JCD 8858.

![Soldadura](./images/MVIMG_20261217_072803.jpg)
![Soldadura](./images/MVIMG_20261217_072808.jpg)

### 10. Desarrollo del firmware mediante ESP-IDF

El firmware se desarrolló utilizando ESP-IDF, el framework oficial de Espressif para programar microcontroladores ESP32.

Se utilizó el lenguaje C y el entorno de desarrollo Visual Studio Code, con las herramientas de ESP-IDF.

ESP-IDF proporciona librerías sobre los periféricos del microcontrolador, administración de tareas, conectividad Wi-Fi, comunicación serial y acceso a temporizadores.

#### 10.1. Instalación de Visual Studio Code y ESP-IDF

Descargar e instalar Visual Studio Code desde:

https://code.visualstudio.com/

Luego, 

1. Abrir Visual Studio Code.
2. Acceder a la sección de extensiones.
3. Buscar `ESP-IDF`.
4. Instalar la extensión de Espressif Systems.
5. Ejecutar `ESP-IDF: Configure ESP-IDF Extension`.

Para este desarrollo se utilizó ESP-IDF 6.1.1. y se necesita instalar las dependencias, como:

- Xtensa GCC para ESP32-S3.
- CMake.
- Ninja.
- Python.

#### 10.2. Abrir el proyecto

Abrir la carpeta raíz del proyecto ESP-IDF.

La estructura general puede organizarse de la siguiente manera:

```text
esp32s3_air_monitor/
├── CMakeLists.txt
└── main/
    ├── CMakeLists.txt
    ├── idf_component.yml
    ├── main.c
```
Como primero se debe elegir a que microcontrolador de Espressif se programa el firmware, se debe indicar 

`ESP-IDF: Set Espressif Device Target`

Seleccionar:

```text
esp32s3
```

Luego, se debe seleccionar el puerto correspondiente. Para Debian 13 Trixie se puede identificar mediante:

```bash
ls /dev/ttyACM*
ls /dev/ttyUSB*
```

El puerto depende del conversor USB-serie o de la interfaz USB utilizada.

Ya configurado, desde la extensión se pueden ejecutar las funciones de compilación, carga y monitor serial en un solo boton, así como rehacer la compilación limpia.

---

#### 10.3. Arquitectura del firmware

El firmware se organiza en módulos funcionales para facilitar la adquisición, el procesamiento y la transmisión de los datos.

Su funcionamiento general comprende:

1. Inicialización del microcontrolador.
2. Configuración de los periféricos y puertos.
4. Conexión a la red Wi-Fi.
6. Adquisición periódica de datos de los sensores.
7. Organización de las mediciones.
8. Publicación de los datos.
9. Actualización de la pantalla OLED.
10. Gestión del estado del sistema.

Para el bloque de código de PMS3003, ```pms_init``` y ```pms_read```

1. Buscar la cabecera de sincronización `0x42 0x4D`.
2. Comprueba la longitud de la trama con checksum.
3. Se decodifica los valores de PM1.0, PM2.5 y PM10.
4. Verificar el checksum.

La validación del checksum es importante para detectar tramas corruptas o lecturas incompletas. y no se validan datos cuyo trama no haya superado las comprobaciones de checksum.

Luego, BME280 se comunica mediante el bus I2C compartido con la pantalla OLED. 

El firmware inicializa el controlador I2C y configura el dispositivo mediante su dirección correspondiente.

Después se realizan las operaciones necesarias para obtener:

- Temperatura.
- Humedad relativa.
- Presión atmosférica.

Las lecturas se convierten a unidades de ingeniería para facilitar su almacenamiento y análisis.

El DHT22 utiliza un protocolo digital de un solo hilo y solo necesita la señal de respuesta del sensor.

Ahora, en la pantalla OLED el firmware actualiza las líneas de visualización con los valores obtenidos de los sensores y los estados de conectividad.

Luego, zumbador se controla mediante el periférico LEDC y perimite una configuración permite establecer una frecuencia de salida y modificar el ciclo de trabajo PWM, teniendo la lógica de activación que se mantiene independiente de la adquisición de datos, de manera que el actuador pueda utilizarse cuando se definan las condiciones de alarma.

Se estableció un intervalo de adquisición de aproximadamente 2 segundos obteniendo así una serie temporal de mediciones adecuado con una frecuencia suficiente para observar variaciones ambientales durante las campañas de recolección.
mático.

---

### 11. Recolección de datos en ambientes abiertos y cerrados

#### 11.1. Objetivo de la recolección

La recolección de datos tiene como propósito construir un conjunto de registros ambientales que permita estudiar el comportamiento de las variables medidas en diferentes condiciones.

Se realizaron campañas de adquisición en ambientes abiertos y cerrados, buscando obtener variabilidad suficiente para estudiar los cambios en la concentración de partículas y las condiciones ambientales.

El sistema registra las mediciones de los sensores de forma periódica y las almacena en un archivo CSV.

#### 11.2. Ambientes cerrados

Los ambientes cerrados permiten estudiar las variaciones de las condiciones del aire en espacios con ventilación limitada o controlada.

Durante las campañas se pueden considerar situaciones como:

- Habitación con puertas y ventanas cerradas.
- Habitación con ventilación natural.
- Espacios con circulación de personas.
- Actividades normales dentro del recinto.
- Cambios en las condiciones de ventilación.

El propósito es observar cómo cambian las concentraciones de partículas y las variables ambientales cuando se modifica el entorno.

#### 11.3. Ambientes abiertos

Los ambientes abiertos permiten observar las mediciones bajo condiciones de ventilación natural y exposición a fuentes externas de partículas.

Se consideran espacios como:

- Zonas verdes.
- Áreas exteriores con circulación de personas.
- Sectores próximos a vías de tránsito.
- Espacios abiertos con diferentes condiciones ambientales.

La recolección en estos lugares permite ampliar la variabilidad del conjunto de datos y estudiar diferencias respecto a los ambientes cerrados.

#### 11.4. Variables recolectadas

El conjunto de datos se construye a partir de ocho variables principales:

| Variable | Sensor | Unidad |
|---|---|---|
| PM1.0 | PMS3003 | µg/m³ |
| PM2.5 | PMS3003 | µg/m³ |
| PM10 | PMS3003 | µg/m³ |
| Temperatura | BME280 | °C |
| Humedad | BME280 | % |
| Presión | BME280 | hPa |
| Temperatura | DHT22 | °C |
| Humedad | DHT22 | % |

La utilización conjunta de los sensores permite estudiar las relaciones entre el material particulado y las variables ambientales.

#### 11.5. Registro y almacenamiento

Cada medición se organiza como un registro con marca temporal, identificador del dispositivo, número de secuencia y valores de los sensores.

El formato CSV facilita su procesamiento mediante Python, Pandas y herramientas de análisis de datos.

Se utiliza una estructura de columnas equivalente a:

```csv
timestamp_utc,device,sequence,pm1,pm25,pm10,bme_temperature,bme_humidity,bme_pressure,dht_temperature,dht_humidity
```

Los valores faltantes se representan mediante campos vacíos.

La marca temporal se registra en UTC para facilitar la organización cronológica y la comparación de diferentes campañas.

---

### 12. Preparación y entrenamiento del modelo de aprendizaje automático

#### 12.1. Objetivo del modelo

Una vez recopilados los registros, se plantea utilizar técnicas de aprendizaje automático para estudiar y predecir el estado del aire a partir de las mediciones históricas.

El modelo se plantea como un problema de clasificación binaria:

- Clase 1: estado del aire apto, de acuerdo con el criterio operativo definido.
- Clase 0: estado del aire no apto, de acuerdo con el criterio operativo definido.

La clasificación debe estar respaldada por un criterio de etiquetado previamente establecido. No se deben asignar etiquetas arbitrarias a los registros.

#### 12.2. Organización temporal de los datos

Se definió una ventana histórica de 10 minutos, con una frecuencia de adquisición de 2 segundos.

Por lo tanto, cada ventana contiene aproximadamente:

\[
N=\frac{600\ s}{2\ s}=300
\]

muestras por variable.

Se utilizan ocho variables de entrada:

1. PM1.0.
2. PM2.5.
3. PM10.
4. Temperatura BME280.
5. Humedad BME280.
6. Presión BME280.
7. Temperatura DHT22.
8. Humedad DHT22.

La entrada del modelo corresponde a una matriz temporal de dimensiones aproximadas:

\[
X \in \mathbb{R}^{300\times 8}
\]

Cada muestra representa un instante y cada columna corresponde a una variable ambiental.

#### 12.3. Horizonte de predicción

El objetivo es predecir el estado del aire 30 minutos después de finalizar la ventana histórica.

Por ejemplo:

| Intervalo | Función |
|---|---|
| 10:00–10:10 | Ventana de entrada |
| 10:10–10:40 | Horizonte de predicción |
| 10:40–10:50 | Intervalo objetivo para determinar la etiqueta |

De esta manera, el modelo no se limita a clasificar las condiciones actuales, sino que busca anticipar el estado del aire en un intervalo futuro.

La etiqueta se asigna utilizando el criterio operativo establecido para el intervalo objetivo.

#### 12.4. Preparación del conjunto de datos

Antes del entrenamiento se realizan operaciones de preprocesamiento:

1. Lectura de los archivos CSV.
2. Conversión de las columnas numéricas.
3. Interpretación de las marcas temporales.
4. Identificación de registros incompletos.
5. Tratamiento de valores faltantes.
6. Organización cronológica.
7. Construcción de ventanas temporales.
8. Asignación de etiquetas.
9. Normalización de las variables.

La normalización es importante porque las variables utilizan diferentes escalas y unidades.

Por ejemplo, las concentraciones de partículas se expresan en µg/m³, la temperatura en °C y la presión en hPa.

El escalador debe ajustarse utilizando exclusivamente los datos de entrenamiento y luego aplicarse sin volver a ajustarlo sobre validación o prueba.

#### 12.5. Separación de entrenamiento, validación y prueba

Se debe evitar dividir aleatoriamente las ventanas cuando estas se superponen temporalmente.

Una división aleatoria puede provocar que ventanas casi idénticas aparezcan tanto en entrenamiento como en prueba, generando una evaluación demasiado optimista.

Por ello, se plantea separar los datos por sesiones de adquisición, días o campañas.

La división comprende:

- Entrenamiento: datos utilizados para ajustar los parámetros del modelo.
- Validación: datos utilizados para evaluar el aprendizaje y seleccionar configuraciones.
- Prueba: datos independientes utilizados para evaluar el comportamiento final.

#### 12.6. Entrenamiento mediante Google Colab

Se utiliza Google Colab como entorno de experimentación para el entrenamiento del modelo.

Su entorno permite utilizar Python y bibliotecas de aprendizaje automático sin requerir que todo el proceso de entrenamiento se ejecute en el ESP32-S3.

Las herramientas previstas incluyen:

- Python.
- Pandas.
- NumPy.
- Matplotlib.
- Scikit-learn.
- TensorFlow/Keras.

El procedimiento general es:

1. Cargar los archivos CSV.
2. Unificar los registros.
3. Limpiar y preparar los datos.
4. Generar las ventanas temporales.
5. Asignar las etiquetas.
6. Separar los conjuntos de entrenamiento, validación y prueba.
7. Normalizar las variables.
8. Definir la arquitectura de la red neuronal.
9. Entrenar el modelo.
10. Evaluar las métricas de clasificación.
11. Guardar el modelo entrenado.

#### 12.7. Evaluación

El modelo debe evaluarse utilizando métricas que permitan analizar sus aciertos y errores.

Entre ellas se encuentran:

- Accuracy.
- Precision.
- Recall.
- F1-score.
- Matriz de confusión.

La exactitud por sí sola no es suficiente, especialmente cuando existe un desequilibrio entre las clases.

También es necesario estudiar los falsos positivos y falsos negativos para comprender las limitaciones del modelo.

#### 12.8. Implementación futura en el ESP32-S3

Después del entrenamiento, se contempla convertir el modelo a TensorFlow Lite y posteriormente a TensorFlow Lite Micro para permitir su ejecución en el ESP32-S3.

La inferencia local permitiría que el dispositivo utilice las mediciones históricas para generar predicciones sin depender permanentemente de un servidor externo.

Esta etapa requiere verificar el tamaño del modelo, el consumo de memoria y la compatibilidad de sus operaciones con TensorFlow Lite Micro.

---

![Prototipo](./images/MVIMG_20261217_072739.jpg)
![Interno](./images/MVIMG_20261217_072717.jpg)

## 14. Sistema de entrenamiento de estación de monitoreo de aire - Mini proyecto 2

### 14.1. Función de la Radxa

La Radxa Dragon Q6A se utiliza como unidad central para recibir, procesar y almacenar las mediciones transmitidas por el ESP32-S3.

En lugar de utilizar un computador permanentemente conectado al microcontrolador, se establece una arquitectura inalámbrica en la que la Radxa proporciona una red local y ejecuta los servicios de adquisición.

La Radxa cumple las siguientes funciones:

- Punto de acceso Wi-Fi.
- Servidor MQTT.
- Recepción de mensajes publicados por el ESP32-S3.
- Almacenamiento de datos en formato CSV.
- Administración de los servicios mediante Docker.

### 14.2. Instalación de Armbian

Armbian es el sistema operativo basado en Linux utilizado en la Radxa.

Su instalación comprende:

1. Descargar la imagen de Armbian compatible con la Radxa Dragon Q6A.
2. Grabar la imagen en el medio de almacenamiento correspondiente.
3. Conectar los periféricos necesarios para el primer arranque.
4. Encender la placa.
5. Completar la configuración inicial del sistema.
6. Configurar el usuario y la contraseña del sistema.
7. Conectarse mediante terminal o SSH.
8. Actualizar los paquetes.

Comandos básicos:

```bash
sudo apt update
sudo apt upgrade -y
```

Es importante utilizar una imagen compatible con el modelo exacto de la placa.

### 14.3. Configuración del punto de acceso Wi-Fi

La Radxa se configuró para proporcionar una red inalámbrica a la que se conecta el ESP32-S3.

Los parámetros de la red utilizada son:

| Parámetro | Valor |
|---|---|
| SSID | RadxaEmbebidos |
| Contraseña | 00000000 |
| Dirección IP de la Radxa en la red AP | 10.42.0.1 |
| Subred | 10.42.0.0/24 |

La interfaz inalámbrica configurada para el punto de acceso es:

```text
wlxbe2f03e0e866
```

La dirección IP `10.42.0.1` se utiliza como dirección del servidor MQTT dentro de la red local.

La configuración de red permite que el ESP32-S3 se conecte directamente a la Radxa sin depender de un router externo.

### 14.4. Instalación de Docker

Docker permite ejecutar servicios aislados mediante contenedores.

Se utiliza para desplegar el broker MQTT y el programa encargado de almacenar los datos.

En Armbian, basado en Debian, la instalación debe realizarse utilizando los repositorios y procedimientos compatibles con la distribución.

Una vez instalado, se comprueba el funcionamiento:

```bash
docker --version
docker compose version
```

Para permitir el uso de Docker desde el usuario habitual:

```bash
sudo usermod -aG docker $USER
```

Después de modificar los grupos, se debe cerrar la sesión y volver a iniciarla.

La disponibilidad de Docker se puede comprobar mediante:

```bash
docker ps
```

### 14.5. Estructura del servidor

El proyecto del servidor se organiza de la siguiente manera:

```text
air-quality-server/
├── docker-compose.yml
├── mosquitto/
│   ├── config/
│   │   ├── mosquitto.conf
│   │   └── passwd
│   ├── data/
│   └── log/
├── receiver/
│   ├── Dockerfile
│   ├── requirements.txt
│   └── receiver.py
└── data/
    └── air_quality.csv
```

Cada directorio cumple una función específica:

| Elemento | Función |
|---|---|
| docker-compose.yml | Define los servicios y su ejecución |
| mosquitto/config | Configuración del broker |
| mosquitto/data | Persistencia del broker |
| mosquitto/log | Registro de actividad |
| receiver | Programa de recepción de datos |
| data | Almacenamiento de los archivos CSV |

---

### 15. Comunicación mediante MQTT

#### 15.1. ¿Por qué MQTT?

MQTT es un protocolo de mensajería ligero basado en el modelo publicación/suscripción.

Se seleccionó porque permite transmitir datos entre dispositivos con una sobrecarga reducida y separar el proceso de adquisición del almacenamiento.

En esta arquitectura, el ESP32-S3 publica los datos y la Radxa los recibe mediante un broker MQTT.

#### 15.2. Broker Mosquitto

Mosquitto se utiliza como broker MQTT.

Su función es recibir los mensajes publicados por el ESP32-S3 y distribuirlos a los clientes que se encuentren suscritos al tópico correspondiente.

El broker se ejecuta dentro de un contenedor Docker.

La configuración utilizada contempla:

```conf
listener 1883 0.0.0.0
allow_anonymous false
password_file /mosquitto/config/passwd
persistence true
persistence_location /mosquitto/data/
log_dest stdout
log_type all
connection_messages true
```

La configuración establece:

- Puerto MQTT 1883.
- Escucha en las interfaces disponibles del contenedor.
- Autenticación mediante usuario y contraseña.
- Persistencia de datos del broker.
- Registro de eventos en la salida del contenedor.

Se utiliza autenticación para evitar que cualquier dispositivo de la red pueda publicar o consumir información sin credenciales.

#### 15.3. Tópico MQTT

El ESP32-S3 publica sus mediciones en el tópico:

```text
airquality/esp32s3/data
```

El tópico permite identificar los mensajes correspondientes al dispositivo de monitoreo.

El cliente receptor de Python se suscribe a este tópico para obtener los registros.

#### 15.4. Formato JSON

Los datos se transmiten utilizando JSON.

La estructura de los mensajes comprende:

```json
{
  "device": "ESP32S3_AIR_01",
  "sequence": 1,
  "pms3003": {
    "pm1": 0,
    "pm25": 0,
    "pm10": 0
  },
  "bme280": {
    "temperature": 0,
    "humidity": 0,
    "pressure": 0
  },
  "dht22": {
    "temperature": 0,
    "humidity": 0
  }
}
```

Los valores mostrados son ilustrativos y no corresponden a una medición real.

La estructura separa los datos de cada sensor para facilitar su interpretación y procesamiento en el servidor.

#### 15.5. Receptor Python

Se desarrolló un programa en Python encargado de recibir los mensajes MQTT y almacenarlos en un archivo CSV.

El programa utiliza la biblioteca Paho MQTT para conectarse al broker.

Sus funciones principales son:

1. Establecer conexión con Mosquitto.
2. Suscribirse al tópico del dispositivo.
3. Recibir los mensajes JSON.
4. Interpretar los campos de los sensores.
5. Obtener la marca temporal UTC de recepción cuando el mensaje no contiene una.
6. Organizar los valores en columnas.
7. Guardar cada registro en el archivo CSV.

El archivo de salida utiliza las siguientes columnas:

```text
timestamp_utc
device
sequence
pm1
pm25
pm10
bme_temperature
bme_humidity
bme_pressure
dht_temperature
dht_humidity
```

La información almacenada puede utilizarse posteriormente para análisis estadístico, visualización y entrenamiento del modelo.

#### 15.6. Ejecución mediante Docker Compose

Docker Compose permite ejecutar el broker y el receptor de datos como servicios independientes.

La configuración del proyecto define:

- Un servicio Mosquitto.
- Un servicio receptor Python.
- Los puertos necesarios.
- Los volúmenes persistentes.
- Las variables de configuración.
- Las dependencias entre servicios.

Desde el directorio del proyecto se utilizan los comandos:

```bash
docker compose up -d --build
```

Para comprobar los contenedores:

```bash
docker compose ps
```

Para consultar los registros:

```bash
docker compose logs -f
```

Para detener los servicios:

```bash
docker compose down
```

La persistencia de los volúmenes permite conservar los registros aunque los contenedores se reinicien.

---

### 16. Integración del ESP32-S3 con la Radxa

Una vez configurado el servidor, el ESP32-S3 se conecta a la red inalámbrica proporcionada por la Radxa.

Los parámetros utilizados en el firmware son:

| Parámetro | Configuración |
|---|---|
| SSID | RadxaEmbebidos |
| Broker MQTT | 10.42.0.1 |
| Puerto | 1883 |
| Usuario MQTT | airmonitor |
| Tópico | airquality/esp32s3/data |
| Protocolo | MQTT sobre TCP/IP |

La contraseña MQTT se configura de manera independiente de la contraseña Wi-Fi.

El procedimiento de comunicación es el siguiente:

1. El ESP32-S3 inicia sus periféricos.
2. Se conecta a la red Wi-Fi.
3. Obtiene conectividad con la Radxa.
4. Establece una conexión con Mosquitto.
5. Realiza las lecturas de los sensores.
6. Construye un mensaje JSON.
7. Publica el mensaje en el tópico correspondiente.
8. El receptor Python obtiene el mensaje.
9. El servidor almacena los valores en el archivo CSV.

La arquitectura permite separar las responsabilidades: el ESP32-S3 se encarga de adquirir los datos, mientras que la Radxa centraliza su recepción y almacenamiento.

---

### 17. Integración general del sistema

La arquitectura final se divide en tres bloques principales.

## 17.1. Bloque de hardware

Incluye:

- Fuente externa de 5 VDC.
- Regulador AMS1117-3.3.
- Protección ESD.
- ESP32-S3.
- PMS3003.
- BME280.
- DHT22.
- Pantalla OLED.
- Zumbador pasivo.

## 17.2. Bloque de firmware

Incluye:

- Inicialización de periféricos.
- Adquisición UART.
- Adquisición I2C.
- Lectura digital del DHT22.
- Procesamiento de mediciones.
- Visualización OLED.
- Control PWM.
- Conectividad Wi-Fi.
- Publicación MQTT.

## 17.3. Bloque de servidor y análisis

Incluye:

- Radxa Dragon Q6A.
- Armbian.
- Punto de acceso Wi-Fi.
- Docker.
- Mosquitto.
- Receptor Python.
- Almacenamiento CSV.
- Preparación de datos.
- Entrenamiento del modelo.

La integración de estos bloques permite construir una plataforma de adquisición de datos ambientales que puede ampliarse posteriormente con herramientas de análisis y predicción.

---

### 18. Consideraciones y limitaciones

Durante el desarrollo se deben tener presentes las siguientes limitaciones:

1. El PMS3003 mide material particulado, pero no identifica directamente la composición química de las partículas.
2. El BME280 y el DHT22 proporcionan mediciones ambientales complementarias, pero sus valores pueden presentar diferencias por tolerancia y ubicación.
3. El AMS1117 es un regulador lineal y su disipación térmica depende de la corriente consumida.
4. La estabilidad de la fuente de 5 V es importante para evitar reinicios y errores durante la transmisión Wi-Fi.
5. La protección ESD debe verificarse de acuerdo con la interfaz y las características eléctricas de los supresores.
6. El zumbador debe utilizarse respetando los límites eléctricos de los GPIO.
7. La calidad del modelo de aprendizaje automático depende de la cantidad, diversidad y calidad de los datos recolectados.
8. La clasificación de aire apto y no apto requiere un criterio operativo explícito.
9. La predicción a 30 minutos debe evaluarse con campañas de prueba independientes.
10. El sistema es un prototipo experimental y no reemplaza instrumentos certificados de medición ambiental.

---

### 19. Estado del desarrollo

| Etapa | Actividad | Estado |
|---|---|---|
| Hardware | Selección del ESP32-S3 | Realizado |
| Hardware | Selección de sensores y actuadores | Realizado |
| Hardware | Definición de GPIO | Realizado |
| Alimentación | Diseño con entrada de 5 VDC | Definido |
| Alimentación | Regulación AMS1117-3.3 | Incorporada al diseño |
| Protección | Selección de PGB1010603NR | Incorporada al diseño |
| Diseño PCB | Esquemático y layout en KiCad | Realizado |
| Fabricación | Fabricación mediante PCBWay | Realizada |
| Montaje | Soldadura manual | Realizada |
| Firmware | Desarrollo en ESP-IDF | En desarrollo |
| Comunicación | Configuración Wi-Fi | Implementada en firmware |
| Servidor | Configuración de Radxa y Armbian | Realizada |
| Servidor | Broker Mosquitto en Docker | Configurado y probado |
| Servidor | Receptor Python y CSV | Configurado y probado |
| Integración | Publicación desde el ESP32-S3 | Pendiente de validación integral |
| Datos | Recolección en ambientes abiertos y cerrados | En desarrollo |
| IA | Preparación y etiquetado del conjunto de datos | En desarrollo |
| IA | Entrenamiento y evaluación del modelo | Pendiente de resultados finales |
| IA | Inferencia local en ESP32-S3 | Trabajo postumo |

---

### 20. Conclusiones

Para el proyecto de sistemas embebidos se permite concluir con la puesta a prueba del miniproyecto 1, que se realizó de manera adecuada y que cumple con los requisitos vistos en demostración, con entrenamiento local. Ahora, se vió que hubo dificultades al momento de implementar IA local en la Radxa Dragon Q6A debido a que se requieren librerías que en su documentación oficial no se encuentra, y que en foros se vé limitada la NPU ya que se necesita la SDK de Qualcomm, que es de uso cerrado. Se promueve el uso de herramientas libres en este proyecto, por lo que la instalación de dependencias para ejecutar el reentrenamiento de los datos será próximamente.

---

# 21. Referencias

- Espressif Systems. Documentación oficial de ESP32-S3 y ESP-IDF: https://docs.espressif.com/projects/esp-idf/
- Espressif Systems. ESP-IDF Programming Guide: https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/
- Bosch Sensortec. BME280 – Environmental Sensor.
- Aosong. DHT22 / AM2302 – Digital Temperature and Humidity Sensor.
- Plantower. PMS3003 – Digital Universal Particle Concentration Sensor.
- Solomon Systech. SSD1306 – OLED Display Controller.
- Advanced Monolithic Systems. AMS1117 – Low Dropout Voltage Regulator.
- Littelfuse. PULSE-GUARD PGB1 Series – ESD Suppressors.
- KiCad. Documentación oficial: https://docs.kicad.org/
- PCBWay. Servicio de fabricación de PCB: https://www.pcbway.com/
- Eclipse Mosquitto. Documentación: https://mosquitto.org/documentation/
- Docker. Documentación oficial: https://docs.docker.com/
- Armbian. Documentación oficial: https://docs.armbian.com/
- TensorFlow. Documentación: https://www.tensorflow.org/

---