
export default {
    fingerprint: [
        {
            manufacturerName: 'CUSTOM',
            modelID: 'CAM-MOUNT',
        },
    ],

    model: 'CAM-MOUNT',
    vendor: 'DIY',
    description: 'camera mount to rotate camera [180°]',
    icon: 'device_icons/camera_mount.png',

    fromZigbee: [
        {
            cluster: 'genLevelCtrl',
            type: ['attributeReport', 'readResponse'],
            convert: (model, msg) => {
                if (msg.data && msg.data.currentLevel !== undefined) {
                    return {
                        position: msg.data.currentLevel, // the firmware uses degrees directly (0-180)
                    };
                }
            },
        },
    ],

    toZigbee: [
        {
            key: ['position'],
            convertSet: async (entity, key, value) => {
                const angle = Math.round(Math.max(0, Math.min(180, value)));

                await entity.command(
                    'genLevelCtrl',
                    'moveToLevel',
                    {
                        level: angle,
                        transtime: 0,
                        optionsMask: 0,
                        optionsOverride: 0,
                    },
                    { disableDefaultResponse: true }
                );

                return { state: { position: angle } };
            },
            convertGet: async (entity, key, meta) => {
                await entity.read('genLevelCtrl', ['currentLevel']);
            },
        },
    ],

    exposes: [
        {
            type: 'numeric',
            name: 'position',
            property: 'position',
            access: 7,   // STATE | SET | GET
            unit: '°',
            value_min: 0,
            value_max: 180,
            description: 'Servo angle',
        },
    ],
};
