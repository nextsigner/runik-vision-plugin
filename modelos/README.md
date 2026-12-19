# Modelos

| Archivo | Nombre en el plugin | Uso |
|---|---|---|
| `nanodet-ELite2_512` | `preciso` | El de siempre en celulares de 64 bits |
| `nanodet-ELite1_416` | `rapido` | El de siempre en los de 32 bits |

Son los modelos EfficientNet-Lite de [NanoDet](https://github.com/RangiLyu/nanodet), de RangiLyu, con licencia
Apache 2.0, entrenados con las 80 clases de COCO. Los archivos ya convertidos a ncnn salen de
[nihui/ncnn-android-nanodet](https://github.com/nihui/ncnn-android-nanodet), commit `321276b`, sin cambios.
