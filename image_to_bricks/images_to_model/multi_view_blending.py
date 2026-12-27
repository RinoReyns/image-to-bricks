"""--shape-views-mode blend: mix TRELLIS.2's per-picture predictions per voxel (idea from ComfyUI-Trellis2's multi-view
samplers by visualbruno and cuzelac; written anew here).

Each sampling step runs the model once per picture. A voxel takes the predictions of the pictures whose camera it
faces: weight = softmax over the pictures of BLEND_TEMPERATURE * (position . camera direction), with the position
centred on the occupied grid and scaled to [-1, 1]. A voxel on the front of the body follows the front picture, one on
the right flank the right picture, one in the middle all of them about equally. The weights sum to 1 per voxel, so
classifier-free guidance applied per picture and then mixed equals guidance applied to the mixed prediction.

The tensors stay with the caller: a TensorBackend moves weights to and from numpy, so this module needs no torch.
"""

from collections.abc import Callable, Iterator, Sequence
from contextlib import contextmanager
from dataclasses import dataclass, field
from typing import Any, Final, Protocol, runtime_checkable

import numpy as np

from image_to_bricks.images_to_model.projection import FRONT_DIRECTION
from image_to_bricks.images_to_model.type_aliases import AnyArray, FloatArray, IntArray
from image_to_bricks.images_to_model.view_geometry import (
    DIRECTION_VECTORS,
    DIRECTIONS,
    LEFT_SIDE_SIGN,
    assign_view_directions,
)

SPATIAL_AXES: Final = 3
SPARSE_COORDINATE_COLUMNS: Final = slice(1, 1 + SPATIAL_AXES)  # TRELLIS sparse coords: [batch, x, y, z]
DENSE_SPATIAL_AXES: Final = slice(2, 2 + SPATIAL_AXES)  # TRELLIS dense latents: [batch, channels, x, y, z]
INFERENCE_ATTRIBUTE: Final = "_inference_model"  # the sampler method that turns (model, x_t, t, cond) into a velocity

GridPositions = Callable[[IntArray], FloatArray]  # grid indices [n, 3] -> y-up positions in [-1, 1], [n, 3]
# a sampler's bound _inference_model(model, x_t, t, cond, **options) -> velocity (a torch tensor or SparseTensor)
Inference = Callable[..., Any]


class TensorBackend(Protocol):
    """Moves arrays between numpy and the sampler's tensors (torch in production, numpy in tests)."""

    def to_numpy(self, tensor: object) -> AnyArray:
        """The tensor's values as a numpy array."""
        ...

    def to_tensor_like(self, values: FloatArray, tensor: object) -> object:
        """values as a tensor on the device and with the float type of `tensor`."""
        ...


@runtime_checkable
class SparseLatent(Protocol):
    """The part of a TRELLIS SparseTensor the blending uses (voxel coords [n, 4], features [n, channels])."""

    coords: object
    feats: object

    def replace(self, feats: object) -> "SparseLatent":
        """The same voxels with other features."""
        ...


@runtime_checkable
class DenseLatent(Protocol):
    """A dense latent [batch, channels, x, y, z] (torch tensor or numpy array)."""

    shape: Sequence[int]


def centre_grid_indices(grid_indices: IntArray) -> FloatArray:
    """Grid indices [n, 3] centred on the middle of their bounding box and scaled so the longest side spans [-1, 1]
    (a single cell or a flat layer keeps its other axes at 0)."""
    indices = np.asarray(grid_indices, dtype=np.float64)
    low, high = indices.min(axis=0), indices.max(axis=0)
    half_extent = max(float((high - low).max()) / 2.0, 1.0)
    centred: FloatArray = (indices - (low + high) / 2.0) / half_extent
    return centred


def find_camera_vectors(view_names: Sequence[str]) -> FloatArray:
    """Unit vector [views, 3] from the character towards each named picture's camera (y up, front at +z)."""
    directions = assign_view_directions(DIRECTIONS.index(FRONT_DIRECTION), LEFT_SIDE_SIGN)
    return np.array([DIRECTION_VECTORS[directions[name]] for name in view_names], dtype=np.float64)


def compute_view_weights(positions: FloatArray, view_names: Sequence[str], temperature: float) -> FloatArray:
    """Weight [views, n] of each picture at each y-up position [n, 3]: softmax over the pictures of
    temperature * (position . camera vector). Each column sums to 1."""
    scores = temperature * (find_camera_vectors(view_names) @ np.asarray(positions, dtype=np.float64).T)
    exponentials = np.exp(scores - scores.max(axis=0, keepdims=True))
    weights: FloatArray = exponentials / exponentials.sum(axis=0, keepdims=True)
    return weights


def list_dense_grid_indices(spatial_shape: Sequence[int]) -> IntArray:
    """Index [x, y, z] of every cell of a dense grid, in C order (as reshape(-1) lists them), [cells, 3]."""
    indices: IntArray = np.indices(tuple(spatial_shape)).reshape(SPATIAL_AXES, -1).T
    return indices


@dataclass(frozen=True)
class BlendSettings:
    """How the blend weighs the pictures: grid indices -> y-up positions, softmax temperature, tensor backend."""

    grid_positions: GridPositions
    temperature: float
    backend: TensorBackend


@dataclass
class ViewConditions:
    """The per-picture conditions of one stage, found by the condition the pipeline passes on (the front picture's,
    the very same object)."""

    front_condition: object
    view_conditions: Sequence[object]


@dataclass
class BlendedInference:
    """Stands in for a sampler's _inference_model: one inference per picture, mixed per voxel."""

    inference: Inference
    stages: Sequence[ViewConditions]
    view_names: Sequence[str]
    blending: BlendSettings
    dense_weights_by_shape: dict[tuple[int, ...], FloatArray] = field(default_factory=dict)

    def __call__(self, model: object, x_t: object, t: float, cond: object, **options: object) -> object:
        """The mixed velocity for x_t (dense latent or SparseTensor)."""
        conditions = self.find_view_conditions(cond)
        if isinstance(x_t, SparseLatent):
            return self.blend_sparse(model, x_t, t, conditions, options)
        if isinstance(x_t, DenseLatent):
            return self.blend_dense(model, x_t, t, conditions, options)
        raise TypeError(f"blend: cannot weigh a {type(x_t).__name__} latent")

    def find_view_conditions(self, front_condition: object) -> Sequence[object]:
        """The per-picture conditions of the stage the pipeline is sampling. Raises LookupError for an unknown one."""
        for stage in self.stages:
            if stage.front_condition is front_condition:
                return stage.view_conditions
        raise LookupError("blend: the sampler got a condition that belongs to no --shape-views stage")

    def blend_dense(
        self, model: object, x_t: DenseLatent, t: float, conditions: Sequence[object], options: dict[str, object]
    ) -> object:
        """Weighted sum of the per-picture velocities of a dense latent [batch, channels, x, y, z]."""
        spatial_shape = tuple(int(size) for size in x_t.shape[DENSE_SPATIAL_AXES])
        if spatial_shape not in self.dense_weights_by_shape:
            positions = self.blending.grid_positions(list_dense_grid_indices(spatial_shape))
            weights = compute_view_weights(positions, self.view_names, self.blending.temperature)
            self.dense_weights_by_shape[spatial_shape] = weights.reshape(len(self.view_names), 1, 1, *spatial_shape)
        total: Any = None
        for condition, weights in zip(conditions, self.dense_weights_by_shape[spatial_shape], strict=True):
            prediction = self.inference(model, x_t, t, condition, **options)
            weighted = prediction * self.blending.backend.to_tensor_like(weights, prediction)
            total = weighted if total is None else total + weighted
        return total

    def blend_sparse(
        self, model: object, x_t: SparseLatent, t: float, conditions: Sequence[object], options: dict[str, object]
    ) -> object:
        """Weighted sum of the per-picture velocities of a SparseTensor (weights per voxel, from its coords)."""
        coords = self.blending.backend.to_numpy(x_t.coords)
        positions = self.blending.grid_positions(coords[:, SPARSE_COORDINATE_COLUMNS])
        weights = compute_view_weights(positions, self.view_names, self.blending.temperature)
        predictions = [self.inference(model, x_t, t, condition, **options) for condition in conditions]
        total_features: Any = None
        for prediction, view_weights in zip(predictions, weights, strict=True):
            column = self.blending.backend.to_tensor_like(view_weights[:, np.newaxis], prediction.feats)
            weighted = prediction.feats * column
            total_features = weighted if total_features is None else total_features + weighted
        return predictions[0].replace(total_features)


@contextmanager
def blend_sampler_predictions(
    samplers: Sequence[object], stages: Sequence[ViewConditions], view_names: Sequence[str], blending: BlendSettings
) -> Iterator[None]:
    """While the block runs, every sampler mixes its per-picture predictions (its _inference_model is replaced on
    the instance); afterwards the samplers are as before, also when the block raises."""
    for sampler in samplers:
        original: Inference = getattr(sampler, INFERENCE_ATTRIBUTE)
        vars(sampler)[INFERENCE_ATTRIBUTE] = BlendedInference(original, stages, view_names, blending)
    try:
        yield
    finally:
        for sampler in samplers:
            vars(sampler).pop(INFERENCE_ATTRIBUTE, None)
