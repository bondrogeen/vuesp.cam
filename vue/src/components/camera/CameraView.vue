<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref } from 'vue';

import {
  VButton,
  VCard,
  VIcon,
  VSegmentedControl,
  VSelect,
  VSlider,
  VSwitch,
} from 'vuesp-components/components';
import { CMD, KEY } from '@/generated/protocol';
import type { ICamera } from '@/generated/protocol';
import { useWebSocketStore } from '@/stores/WebSocketStore';
import { event } from '@/assets/js';
import { useLocale } from '@/composables/useLocale';

const { $t } = useLocale();
const store = useWebSocketStore();
const settings = computed(() => store.main.camera);

const streamKey = ref(0);
const failed = ref(false);
const streamSrc = computed(() => `/stream?t=${streamKey.value}`);
const rotation = computed(() => settings.value.rotation * 90);
const imageStyle = computed(() => (rotation.value ? { transform: `rotate(${rotation.value}deg)` } : {}));

const resolutions = [
  { name: 'QQVGA 160×120', value: 0 },
  { name: 'QVGA 320×240', value: 1 },
  { name: 'CIF 400×296', value: 2 },
  { name: 'VGA 640×480', value: 3 },
  { name: 'SVGA 800×600', value: 4 },
  { name: 'HD 1280×720', value: 5 },
  { name: 'SXGA 1280×1024', value: 6 },
  { name: 'UXGA 1600×1200', value: 7 },
];

const rotations = [
  { label: '0°', value: 0 },
  { label: '90°', value: 1 },
  { label: '180°', value: 2 },
  { label: '270°', value: 3 },
];

const effects = [
  { name: 'None', value: 0 },
  { name: 'Negative', value: 1 },
  { name: 'Grayscale', value: 2 },
  { name: 'Red', value: 3 },
  { name: 'Green', value: 4 },
  { name: 'Blue', value: 5 },
  { name: 'Sepia', value: 6 },
];

const whiteBalance = [
  { name: 'Auto', value: 0 },
  { name: 'Sunny', value: 1 },
  { name: 'Cloudy', value: 2 },
  { name: 'Office', value: 3 },
  { name: 'Home', value: 4 },
];

const nameOf = (items: { name: string; value: number }[], value: number) =>
  items.find((item) => item.value === value)?.name ?? String(value);

const gains = [
  { name: '2x', value: 0 },
  { name: '4x', value: 1 },
  { name: '8x', value: 2 },
  { name: '16x', value: 3 },
  { name: '32x', value: 4 },
  { name: '64x', value: 5 },
  { name: '128x', value: 6 },
];

let saveTimer: ReturnType<typeof setTimeout> | undefined;

function reload() {
  failed.value = false;
  streamKey.value += 1;
}

function send(patch: Partial<ICamera>) {
  store.onSend(KEY.CAMERA, { ...store.main.camera, ...patch, command: CMD.SET });
}

function scheduleSave(patch: Partial<ICamera>) {
  Object.assign(store.main.camera, patch);
  if (saveTimer) clearTimeout(saveTimer);
  saveTimer = setTimeout(() => send(patch), 250);
}

function applyNow(patch: Partial<ICamera>) {
  Object.assign(store.main.camera, patch);
  if (patch.resolution !== undefined) reload();
  send(patch);
}

function toggleFlash() {
  applyNow({ flash: store.main.camera.flash ? 0 : 1 });
}

function resetCamera() {
  store.onSend(KEY.CAMERA, { ...store.main.camera, command: CMD.RESTORE });
  reload();
}

async function capture() {
  const response = await fetch(`/capture?t=${Date.now()}`, { cache: 'no-store' });
  if (!response.ok) {
    failed.value = true;
    return;
  }
  const blob = await response.blob();
  const url = URL.createObjectURL(blob);
  const image = new Image();
  image.src = url;
  await image.decode();
  const angle = (rotation.value * Math.PI) / 180;
  const swap = rotation.value === 90 || rotation.value === 270;
  const canvas = document.createElement('canvas');
  canvas.width = swap ? image.height : image.width;
  canvas.height = swap ? image.width : image.height;
  const context = canvas.getContext('2d');
  if (!context) return;
  context.translate(canvas.width / 2, canvas.height / 2);
  context.rotate(angle);
  context.drawImage(image, -image.width / 2, -image.height / 2);
  URL.revokeObjectURL(url);
  canvas.toBlob((result) => {
    if (!result) return;
    const link = document.createElement('a');
    link.href = URL.createObjectURL(result);
    link.download = `vuesp-cam-${Date.now()}.jpg`;
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 1000);
  }, 'image/jpeg', 0.92);
}

const toggles = [
  { key: 'hmirror', label: 'mirrorH' },
  { key: 'vflip', label: 'mirrorV' },
  { key: 'colorbar', label: 'colorbar' },
  { key: 'aec', label: 'aec' },
  { key: 'agc', label: 'agc' },
  { key: 'awb', label: 'awb' },
  { key: 'aec2', label: 'aec2' },
  { key: 'awbGain', label: 'awbGain' },
  { key: 'dcw', label: 'dcw' },
  { key: 'bpc', label: 'bpc' },
  { key: 'wpc', label: 'wpc' },
  { key: 'rawGma', label: 'rawGma' },
  { key: 'lenc', label: 'lenc' },
  { key: 'denoise', label: 'denoise' },
] as const;

function requestCamera() {
  store.onSend(KEY.CAMERA, { ...store.main.camera, command: CMD.GET });
}

onMounted(() => {
  requestCamera();
  event.on('connected', requestCamera);
});

onBeforeUnmount(() => {
  if (saveTimer) clearTimeout(saveTimer);
  event.off('connected', requestCamera);
});
</script>

<template>
  <VCard>
    <div class="relative aspect-video w-full overflow-hidden rounded-md bg-black/40">
      <img
        v-if="!failed"
        :key="streamKey"
        :src="streamSrc"
        :style="imageStyle"
        class="size-full object-contain transition-transform duration-300"
        alt="ESP32-CAM stream"
        @error="failed = true"
      />
      <div v-else class="flex size-full flex-col items-center justify-center gap-3 text-center text-sm text-gray-main">
        <VIcon name="camera" class="size-8 text-cyan-main" />
        <p>{{ $t('camera.unavailable') }}</p>
        <VButton color="cyan" variant="soft" @click="reload">{{ $t('camera.retry') }}</VButton>
      </div>
    </div>

    <div class="mt-4 flex flex-wrap items-center gap-2">
      <VButton :color="settings.flash ? 'cyan' : 'blue'" variant="soft" @click="toggleFlash">
        <VIcon name="sun" class="size-4" />
        {{ $t('camera.flash') }} {{ settings.flash ? 'ON' : 'OFF' }}
      </VButton>
      <VButton color="cyan" variant="soft" @click="reload">
        <VIcon name="refresh" class="size-4" />
        {{ $t('camera.reload') }}
      </VButton>
      <VButton color="blue" variant="soft" @click="capture">
        <VIcon name="download" class="size-4" />
        {{ $t('camera.capture') }}
      </VButton>
      <VButton color="blue" variant="soft" @click="resetCamera">
        <VIcon name="restart" class="size-4" />
        {{ $t('camera.reset') }}
      </VButton>
      <span class="text-xs text-gray-main">{{ $t('camera.hint') }}</span>
      <span v-if="settings.ready" class="text-xs text-cyan-main">
        {{ settings.pid === 0x26 ? 'OV2640' : `PID 0x${settings.pid.toString(16)}` }}
      </span>
    </div>
  </VCard>

  <VCard :title="$t('camera.settings')" class="mt-4">
    <div class="grid grid-cols-1 gap-4 md:grid-cols-2 xl:grid-cols-3">
      <VSelect
        :items="resolutions"
        :model-value="nameOf(resolutions, settings.resolution)"
        :label="$t('camera.resolution')"
        @change="(item) => applyNow({ resolution: Number(item.value) })"
      />
      <VSegmentedControl
        :items="rotations"
        :model-value="settings.rotation"
        @update:model-value="(value) => scheduleSave({ rotation: Number(value) })"
      />
      <VSlider
        :model-value="settings.quality"
        :min="4"
        :max="63"
        :step="1"
        :label="$t('camera.quality')"
        show-value
        @update:model-value="(value) => scheduleSave({ quality: value })"
      />
      <VSlider
        :model-value="settings.brightness"
        :min="-2"
        :max="2"
        :step="1"
        :label="$t('camera.brightness')"
        show-value
        @update:model-value="(value) => scheduleSave({ brightness: value })"
      />
      <VSlider
        :model-value="settings.contrast"
        :min="-2"
        :max="2"
        :step="1"
        :label="$t('camera.contrast')"
        show-value
        @update:model-value="(value) => scheduleSave({ contrast: value })"
      />
      <VSlider
        :model-value="settings.saturation"
        :min="-2"
        :max="2"
        :step="1"
        :label="$t('camera.saturation')"
        show-value
        @update:model-value="(value) => scheduleSave({ saturation: value })"
      />
      <VSlider
        :model-value="settings.sharpness"
        :min="-2"
        :max="2"
        :step="1"
        :label="$t('camera.sharpness')"
        show-value
        @update:model-value="(value) => scheduleSave({ sharpness: value })"
      />
      <VSelect
        :items="effects"
        :model-value="nameOf(effects, settings.effect)"
        :label="$t('camera.effect')"
        @change="(item) => applyNow({ effect: Number(item.value) })"
      />
      <VSelect
        :items="whiteBalance"
        :model-value="nameOf(whiteBalance, settings.wbMode)"
        :label="$t('camera.wb')"
        @change="(item) => applyNow({ wbMode: Number(item.value) })"
      />
      <VSelect
        :items="gains"
        :model-value="nameOf(gains, settings.agcGain)"
        :label="$t('camera.gain')"
        @change="(item) => applyNow({ agcGain: Number(item.value) })"
      />
      <VSlider
        :model-value="settings.aeLevel"
        :min="-2"
        :max="2"
        :step="1"
        :label="$t('camera.aeLevel')"
        show-value
        @update:model-value="(value) => scheduleSave({ aeLevel: value })"
      />
      <VSlider
        :model-value="settings.aecValue"
        :min="0"
        :max="1200"
        :step="10"
        :label="$t('camera.aecValue')"
        show-value
        @update:model-value="(value) => scheduleSave({ aecValue: value })"
      />
    </div>

    <div class="mt-6 grid grid-cols-1 gap-3 sm:grid-cols-2 xl:grid-cols-4">
      <VSwitch
        v-for="item in toggles"
        :key="item.key"
        :model-value="Boolean(settings[item.key])"
        :label="$t(`camera.${item.label}`)"
        @update:model-value="(value) => applyNow({ [item.key]: value ? 1 : 0 })"
      />
    </div>

    <p class="mt-4 text-xs text-gray-main">{{ $t('camera.experimental') }}</p>
  </VCard>
</template>
