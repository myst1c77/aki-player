"""Compile the RIFE flow estimator for TensorRT RTX, leaving final warping to CUDA."""

from pathlib import Path
import sys
import numpy as np
import onnx as o
import tensorrt_rtx_bindings as trt

src = Path(sys.argv[1])
w, h = map(int, sys.argv[2:4])
assert not w % 128 and not h % 128
model = o.load(src)
g = model.graph
for dim, n in zip(g.input[0].type.tensor_type.shape.dim, (1, 11, h, w)):
    dim.dim_value = n
# Output offsets in pixels for both frames and blending weight, before GridSample.
del g.output[:]
g.output.append(
    o.helper.make_tensor_value_info("motion", o.TensorProto.FLOAT, [1, 5, h, w])
)
g.node.append(
    o.helper.make_node(
        "Concat", ["/Add_7_output_0", "/Sigmoid_output_0"], ["motion"], axis=1
    )
)
needed = {"motion"}
for i in reversed(range(len(g.node))):
    n = g.node[i]
    if needed.intersection(n.output):
        needed.update(n.input)
    else:
        del g.node[i]
# Explicit float16 layers. Keep scaling constants in float32 for opset 16.
for t in list(g.initializer) + [
    a.t for n in g.node for a in n.attribute if a.type == o.AttributeProto.TENSOR
]:
    if t.data_type == o.TensorProto.FLOAT:
        values = o.numpy_helper.to_array(t)
        if values.shape == (4,) and values[0] == values[1] == 1:
            continue
        t.CopyFrom(o.numpy_helper.from_array(values.astype("float16"), t.name))
for v in [g.input[0], g.output[0]]:
    v.type.tensor_type.elem_type = o.TensorProto.FLOAT16
o.checker.check_model(model)
logger = trt.Logger(trt.Logger.WARNING)
builder = trt.Builder(logger)
net = builder.create_network()
parser = trt.OnnxParser(net, logger)
if not parser.parse(model.SerializeToString()):
    for i in range(parser.num_errors):
        print(parser.get_error(i))
    raise RuntimeError("Invalid network")
config = builder.create_builder_config()
engine = builder.build_serialized_network(net, config)
if not engine:
    raise RuntimeError("Cannot build engine")
Path(sys.argv[4]).write_bytes(bytes(engine))
print("engine", len(bytes(engine)), w, h)
