# shared · lo que comparten servidor y cliente

| Archivo | Qué es |
|---|---|
| [`protocol/opcodes.json`](protocol/opcodes.json) | **Fuente única de los opcodes**: valor, nombre, dirección, estado de sesión en que se acepta y campos. |
| [`protocol/golden.txt`](protocol/golden.txt) | Bytes de referencia que el servidor (C++) y el cliente (GDScript) deben producir y leer exactamente igual. |

## Reglas

- **No se editan a mano** los archivos generados (`server/src/common/opcodes.hpp` y el `.gd` del cliente). Se edita `opcodes.json` y se ejecuta:

  ```bash
  python tools/protocol/gen.py          # regenera
  python tools/protocol/gen.py --check  # comprueba que lo generado está al día (lo hacen los tests)
  ```

- **Tipos de campo:** `u8`, `u16`, `u32`, `u64`, `i32`, `f32` (IEEE 754) y `string` (u16 de longitud + UTF-8). Todo en little-endian.
- **Cabecera de paquete:** opcode `u16` + longitud del contenido `u16`, y después el contenido. Tamaño máximo del contenido: 16 KB.
- **Nombres:** `CMSG_*` de cliente a servidor, `SMSG_*` de servidor a cliente.
- **`service`:** a qué servidor va cada opcode, `authserver` o `worldserver`. Rangos: `0x0001-0x00FF` worldserver básico, `0x0100-0x01FF` authserver.
- **Enums:** los valores con nombre (como `LogonResult`) se declaran en la sección `enums`, numerados desde 0 en orden; un campo los usa con `"enum": "<nombre>"`. Se generan en los dos lados, así que el cliente nunca los escribe a mano. Para no romper clientes antiguos, los valores nuevos se añaden siempre al final.
- Si se añade un tipo de campo o se cambia la codificación, se añade una línea a `golden.txt` y los tests de los dos lados deben pasar.
- Al cambiar el formato de un mensaje existente, se sube `version` en `opcodes.json`.
