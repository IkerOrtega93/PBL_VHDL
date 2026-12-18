# MY_IP_HALL_2_DIV · Medida de velocidad

La instancia `MY_IP_HALL_2_DIV_0` tiene base AXI `0x43C30000`. Recibe las dos señales Hall ya filtradas y entrega la velocidad en Q16.16 (16 bits enteros y 16 decimales).

| Offset | Acceso | Campo |
|---|---|---|
| `0x00` | R/W | Bit 0. Reset activo a 1 |
| `0x04` | R | RPM medias de las 8 últimas medidas, Q16.16 |
| `0x08` | R | RPM de la última medida, Q16.16 |
| `0x0C` | R | Bit 0. Sentido de giro |
| `0x10` | R | Duración en µs del último pulso (0 = parado) |

La IP mide la duración de un pulso completo del Hall verde, de flanco de bajada a flanco de bajada, con una base de tiempos de 1 µs. El Hall azul solo se usa para el sentido. Un núcleo Divider Generator calcula `rpm(Q16.16) = 4 096 000 000 / duración_µs`, que equivale a `62 500 / duración_µs` RPM. Los pulsos de menos de 100 µs se descartan como ruido. Si pasan más de 100 ms sin pulso, la velocidad se pone a 0.

| Puerto | Uso |
|---|---|
| `hall_verde_filtro`, `hall_azul_filtro` | Salidas de `MY_IP_FILTRO_VERDE` y `MY_IP_FILTRO_AZUL` |
| `rpm_medio_sal[31:0]` | Velocidad media hacia `MY_IP_PI_REG_G5_0/rpm_in` |
| `rpm_instant_sal[31:0]` | Velocidad instantánea (sin conectar) |

El firmware lee `0x04` y lo divide entre 65536. Fuentes de referencia: `IPS/MY_IP_HALL_2_DIV_1_0/hdl/my_hall_II_div.vhd`.

[Catálogo](../README.md)
