# LimpiaTEC – Robot recolector de hojas

## Introducción

**LimpiaTEC** es un proyecto de robótica desarrollado con el objetivo de identificar y recoger hojas del suelo mediante un robot móvil, busca contribuir al mantenimiento de las instalaciones del Tecnológico de Monterrey, ayudando a evitar la acumulación de hojas en las coladeras y posibles obstrucciones durante las lluvias.
El robot integra motores DC, servomotores, sensores, una ESP32 y una ESP32-CAM para realizar tareas de desplazamiento, detección de obstáculos y reconocimiento de hojas. Además, utiliza MQTT y Node-RED para facilitar su control y monitoreo.

## Estructura del repositorio

### `CameraWebServer/`
Contiene el código de configuración de la ESP32-CAM, su función es permitir que la cámara se conecte a una red Wi-Fi y genere una transmisión de video, este programa permite verificar que la cámara funciona correctamente y que puede transmitir imágenes a través de la red.

### `LimpiaTec/`
Contiene el código principal del robot, desarrollado en Arduino IDE para la ESP32, se encarga de controlar los cuatro motores DC para el desplazamiento del robot y los dos servomotores que permiten controlar el brazo y la garra. También gestiona el sensor ultrasónico para detectar obstáculos y utiliza MQTT para recibir instrucciones y enviar información a Node-RED.

### `color_filter_2026.py`
Es el programa encargado del procesamiento de imágenes mediante Python y OpenCV, recibe el video transmitido por la ESP32-CAM, utiliza filtros de color HSV para identificar objetos que cumplen con los parámetros establecidos y detecta sus contornos. Cuando identifica una hoja, publica una alerta mediante MQTT para que pueda visualizarse en la interfaz de Node-RED. También utiliza Flask para transmitir el video procesado.

### `PaginaNode-Red.json`
Contiene el archivo JSON con la configuración de la interfaz desarrollada en Node-RED. Incluye el dashboard de control del robot, donde se puede visualizar el video procesado, consultar las alertas de detección de hojas, observar la distancia frontal y enviar comandos para controlar los movimientos del robot.

## Tecnologías utilizadas

- **Arduino IDE:** programación de la ESP32 y ESP32-CAM.
- **Python:** procesamiento de imágenes y comunicación.
- **OpenCV:** reconocimiento de hojas mediante filtros de color y detección de contornos.
- **Flask:** transmisión del video procesado.
- **MQTT (HiveMQ):** comunicación entre los diferentes módulos.
- **Node-RED:** desarrollo de la interfaz de control y monitoreo.
- **ArduinoJson:** manejo de mensajes JSON.
- **ESP32Servo:** control de los servomotores.
